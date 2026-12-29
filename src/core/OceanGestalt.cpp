#include "OceanGestalt.hpp"

#include "Configuration.hpp"
#include "Uniforms.hpp"
#include "asset.hpp"
#include "SceneBuilder.hpp"
#include "TextRenderer.hpp"
#include "WaveProbePass.hpp"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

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
  uniformBridge.init();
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

  auto projection = glm::perspective(glm::radians(getCamera()->getZoom()),
                                     getWindowRatio(), 0.1f, 200.f);

  auto view = camera->getViewMatrix(uniformTime);

  Uniforms uniforms{.projection = projection, .view = view, .time = uniformTime};

  shadowPass->capture(sceneElements, configuration->light->getPosition(),
                      configuration->meshSize * 0.5f, uniformTime,
                      uniformBridge, getWidth(), getHeight());
  uniforms.lightSpaceMatrix = shadowPass->getLightSpaceMatrix();
  uniforms.shadowTexture = shadowPass->getDepthTextureID();

  reflectionPass->capture(sceneElements, skybox.get(), projection, view,
                          uniformTime, uniformBridge, getWidth(), getHeight());
  uniforms.reflectionMatrix = reflectionPass->getReflectionMatrix();
  uniforms.reflectionTexture = reflectionPass->getTextureID();

#ifndef __EMSCRIPTEN__
  uniformBridge.setMatrices(projection, view);
#endif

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
