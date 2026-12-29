#include "OceanGestalt.hpp"

#include "Configuration.hpp"
#include "Uniforms.hpp"
#include "asset.hpp"
#include "glError.hpp"
#include "SceneBuilder.hpp"
#include "Skybox.hpp"
#include "TextRenderer.hpp"
#include "WaveProbePass.hpp"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_operation.hpp>
#include "glm/gtc/type_ptr.hpp"

#include <iostream>
#include <memory>
#include <nlohmann/json.hpp>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

constexpr float TIME_WRAP_WINDOW = 86400.00f;

// our application should keep a reference to the OceanApi
OceanGestalt::OceanGestalt() : Application() {
  configuration = std::make_shared<Configuration>(
      CONFIGURATION_DIR "scene.json", CONFIGURATION_DIR "shader.json",
      CONFIGURATION_DIR "generator.json", CONFIGURATION_DIR "api.json");
  configuration->waveProbe = std::make_shared<WaveProbePass>(configuration);

  SceneBuilder builder(configuration);
  auto scene = builder.build();
  this->camera = scene.camera;
  this->light = scene.light;
  this->skybox = scene.skybox;
  sceneElements = std::move(scene.elements);
  debugControls = DebugControls(configuration, &sceneElements);

  reflectionPass = std::make_unique<ReflectionPass>(configuration->reflectionSize, configuration->reflectionSize);
  shadowPass = std::make_unique<ShadowPass>(configuration->shadowSize);
 
  glEnable(GL_BLEND); 
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

// Uniform buffers aren't supported by GLES
#ifndef __EMSCRIPTEN__
  initUniformBuffers();
#endif
  configuration->textRenderer->setShader(configuration->getShader("text"));
#ifdef DEBUG_GL
  glDumpTextureBindings();
#endif

  surfAudio = std::make_shared<SurfAudio>();
  doOnReady([audio = this->surfAudio]{audio->start();});

  onRender([audio = this->surfAudio, waves = configuration->getWaves(),
            camera = this->camera, running = this->isRunning](float time) {
    if (!running) {
      return;
    }
    auto position = camera->getPosition();
    audio->generateSurf(waves, position, camera->getYaw(), time);
  });
}

void OceanGestalt::runOnce(){
for(auto const& cb : onReadyCallbacks){
      cb();
  }
  onReadyCallbacks.clear();
}

void OceanGestalt::loop() {
  // exit on window close button pressed
  if (glfwWindowShouldClose(getWindow()))
    exit();

  fps.update();

  auto time = glfwGetTime();
  auto interval = time - lastTime;
  lastTime = time;

  //update our time if the simulation is running
  if (isRunning) {
    elapsedTime += interval;
  }

  for(auto const& cb : renderThreadCallbacks){
      cb(elapsedTime);
  }

  auto uniformTime = static_cast<float>(std::fmod(elapsedTime, TIME_WRAP_WINDOW));

  configuration->waveProbe->render(uniformTime);

  projection = glm::perspective(glm::radians(getCamera()->getZoom()),
                                getWindowRatio(), 0.1f, 200.f);

  view = camera->getViewMatrix(uniformTime);
  
  Uniforms uniforms{.projection = projection, .view = view, .time = uniformTime};

#ifndef __EMSCRIPTEN__
  setUniformBuffers(projection, view);
#endif

  // --- Shadow pre-pass ---
  {
    glm::vec3 lightPos = configuration->light->getPosition();
    float halfSize = configuration->meshSize * 0.5f;
    glm::mat4 lightProj = glm::ortho(-halfSize, halfSize, -halfSize, halfSize, 0.1f, 50.0f);
    glm::mat4 lightView = glm::lookAt(lightPos, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 lightSpaceMatrix = lightProj * lightView;

#ifndef __EMSCRIPTEN__
    setUniformBuffers(lightProj, lightView);
#endif
    shadowPass->beginCapture();
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 4.0f);

    Uniforms shadowUniforms{.projection = lightProj, .view = lightView, .time = uniformTime};
    for (auto& element : sceneElements) {
      if (element.name == "waves" || element.name == "camera") continue;
      if (element.drawable) {
        (*element.drawable)->draw(shadowUniforms);
      }
    }

    glDisable(GL_POLYGON_OFFSET_FILL);
    shadowPass->endCapture(getWidth(), getHeight());
#ifndef __EMSCRIPTEN__
    setUniformBuffers(projection, view);
#endif

    uniforms.lightSpaceMatrix = lightSpaceMatrix;
    uniforms.shadowTexture = shadowPass->getDepthTextureID();
  }

  // --- Reflection pre-pass ---
  {
    glm::mat4 reflectY = glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, -1.0f, 1.0f));
    glm::mat4 reflectedView = view * reflectY;
    glm::mat4 reflectionMatrix = projection * reflectedView;

#ifndef __EMSCRIPTEN__
    setUniformBuffers(projection, reflectedView);
#endif
    reflectionPass->beginCapture();
#ifndef __EMSCRIPTEN__
    glEnable(GL_CLIP_DISTANCE0);
#endif
    glFrontFace(GL_CW);

    Uniforms reflUniforms{.projection = projection,
                          .view = reflectedView,
                          .time = uniformTime,
                          .isReflectionPass = 1};
    
    skybox->draw(reflUniforms);


    for (auto& element : sceneElements) {
      if (element.name == "waves") continue;
      if (element.drawable) {
        (*element.drawable)->draw(reflUniforms);
      }
    }
  

    glFrontFace(GL_CCW);
#ifndef __EMSCRIPTEN__
    glDisable(GL_CLIP_DISTANCE0);
#endif
    reflectionPass->endCapture(getWidth(), getHeight());
#ifndef __EMSCRIPTEN__
    setUniformBuffers(projection, view);
#endif

    uniforms.reflectionMatrix = reflectionMatrix;
    uniforms.reflectionTexture = reflectionPass->getTextureID();
  }

  // clear
  glClear(GL_COLOR_BUFFER_BIT);

  glClearColor(0.0f, 0.05f, 0.1f,
               1.0f);  // TODO: we should set this in the environment
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  for( auto element : sceneElements){
    if(element.drawable){
      (*element.drawable)->draw(uniforms);
    }
  }

  debugControls.drawText(fps.getFPSString(), getWidth(), getHeight());
}

void OceanGestalt::initUniformBuffers() {
  glGenBuffers(1, &uboMatrices);
  glBindBuffer(GL_UNIFORM_BUFFER, uboMatrices);
  glBufferData(GL_UNIFORM_BUFFER, 2 * sizeof(glm::mat4), nullptr,
               GL_STATIC_DRAW);
  glBindBuffer(GL_UNIFORM_BUFFER, 0);

  glBindBufferRange(GL_UNIFORM_BUFFER, 0, uboMatrices, 0,
                    2 * sizeof(glm::mat4));
  glCheckError(__FILE__, __LINE__);
}

void OceanGestalt::setUniformBuffers(mat4& projection, mat4& view) const {
  glBindBuffer(GL_UNIFORM_BUFFER, uboMatrices);
  glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(glm::mat4),
                  glm::value_ptr(projection));
  glBufferSubData(GL_UNIFORM_BUFFER, sizeof(glm::mat4), sizeof(glm::mat4),
                  glm::value_ptr(view));
  glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

void OceanGestalt::toggleSimulation() {
  std::cout << "Toggle simulation" << std::endl;
  isRunning = !isRunning;
  muteAudio(!isRunning);
}

void OceanGestalt::processInput(GLFWwindow* window, float deltaTime) {
  if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
    glfwSetWindowShouldClose(window, true);

  //I don't recall why there's this extra layer of indirection around moveables. Shit happens
  if(auto currentMoveable = debugControls.current().moveable){
  auto& moveable = (*currentMoveable)->getMoveable();
  for (auto& [key, direction] : movementKeys) {
    if (glfwGetKey(window, key) == GLFW_PRESS) {
      moveable.ProcessKeyboard( direction, deltaTime);
    }
  }
  }
  

  for (const auto& pair : keyBindings.getKeyBindings()) {
    executeIfPressed(window, pair.first,
                     [action = pair.second, this]() { action(this); });
  }
}

void OceanGestalt::toggleFullscreen(GLFWwindow* window) {
  GLFWmonitor* monitor = glfwGetWindowMonitor(window);
  if (monitor == nullptr) {
    // save position and size
    glfwGetWindowPos(window, &windowXPos, &windowYPos);
    glfwGetWindowSize(window, &restorationWindowWidth, &restorationWindowHeight);

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    monitor = glfwGetPrimaryMonitor();
  } else {
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    monitor = nullptr;
  }
  glfwSetWindowMonitor(window, monitor, windowXPos, windowYPos, restorationWindowWidth,
                       restorationWindowHeight, GLFW_DONT_CARE);
}

void OceanGestalt::doOnReady(const std::function<void()>& callback){ 
  onReadyCallbacks.push_back(callback);
}

void OceanGestalt::onRender(const std::function<void(float)>& callback){
  renderThreadCallbacks.emplace_back(callback);
}

void OceanGestalt::pauseSimulation(bool){
  toggleSimulation();
} 

void OceanGestalt::muteAudio(bool mute) {
  mute ? surfAudio->stop() : surfAudio->start();
}
