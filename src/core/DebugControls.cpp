#include "DebugControls.hpp"

#include "Configuration.hpp"
#include "asset.hpp"
#include "TextRenderer.hpp"
#include "WaveGenerator.hpp"
#include "WaveProbePass.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <thread>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace {
constexpr double TEXT_VISIBLE_TIME = 200;
}

DebugControls::DebugControls(std::shared_ptr<Configuration> configuration,
                             std::vector<SceneElement>* elements)
    : configuration(configuration), elements(elements),
      cursor(elements->begin()) {}

const SceneElement& DebugControls::current() const { return *cursor; }

void DebugControls::toggleNormalDisplay() {
  std::cout << "Toggle normals" << std::endl;
  if (auto drawable = cursor->drawable) {
    (*drawable)->setIfShouldDrawNormals(
        !(*drawable)->getIfShouldDrawNormals());
  }
}

void DebugControls::toggleWireframe() {
  if (auto drawable = cursor->drawable) {
    (*drawable)->setIfShouldDrawWireframe(
        !(*drawable)->getIfShouldDrawWireframe());
  }
}

void DebugControls::toggleMesh() {
  std::cout << "Toggle mesh" << std::endl;
  if (auto drawable = cursor->drawable) {
    (*drawable)->setIfShouldDrawMesh(!(*drawable)->getIfShouldDrawMesh());
  }
}

void DebugControls::toggleDrawTriangles() {
  std::cout << "Toggle triangles" << std::endl;
}

void DebugControls::toggleDrawLines() {
  std::cout << "Toggle lines" << std::endl;
  if (auto drawable = cursor->drawable) {
    (*drawable)->setIfShouldDrawLines(!(*drawable)->getIfShouldDrawLines());
  }
}

void DebugControls::toggleFloating() {
  if (auto moveable = cursor->moveable) {
    auto& m = (*moveable)->getMoveable();
    m.setIsFloating(!m.getIsFloating());
  }
}

void DebugControls::toggleProbe() {
  auto probe = configuration->waveProbe;
  if (!probe) return;
  probe->setEnabled(!probe->enabled());
  std::cout << "Wave probe " << (probe->enabled() ? "enabled" : "disabled")
            << std::endl;
}

void DebugControls::selectNextElement() {
  showText();
  if (++cursor == elements->end()) {
    cursor = elements->begin();
  }
}

void DebugControls::showText() { showingText = true; }

void DebugControls::drawText(const std::string& fpsString, int width,
                             int height) {
  if (!showingText) return;

  // we aren't getting in here enough to worry about optimizing this, yet
  // be sure to update the projection matrix if the window has changed size
  auto screenHeight = static_cast<float>(height);
  configuration->textRenderer->setScreenHeight(screenHeight);
  configuration->textRenderer->setProjection(
      glm::ortho(0.0f, static_cast<float>(width), 0.0f, screenHeight));

  configuration->textRenderer->drawBegin();
  auto textYLocation = screenHeight - 30.f;
  auto textColor = glm::vec4(1.0f);
  auto textSize = 300.f;

  configuration->textRenderer->drawText(fpsString, {10.0f, textYLocation, 0.0f},
                                        textColor, textSize);
  configuration->textRenderer->drawText(current().name,
                                        {200.0f, textYLocation, 0.0f},
                                        textColor, textSize);
  if (auto& mov = cursor->moveable) {
    auto pos = (*mov)->getMoveable().position;
    auto posStr = "(" + std::to_string(static_cast<int>(pos.x)) + ", " +
                  std::to_string(static_cast<int>(pos.y)) + ", " +
                  std::to_string(static_cast<int>(pos.z)) + ")";
    configuration->textRenderer->drawText(posStr, {500.0f, textYLocation, 0.0f},
                                          textColor, textSize);
  }
  configuration->textRenderer->render();

  if (++textVisibleTime > TEXT_VISIBLE_TIME) {
    textVisibleTime = 0;
    showingText = false;
  }
}

void DebugControls::saveScene() {
  for (auto& element : *elements) {
    if (!element.moveable) continue;
    auto pos = (*element.moveable)->getMoveable().position;
    for (auto& cfg : configuration->sceneModels) {
      if (cfg.name == element.name) {
        cfg.position = pos;
        break;
      }
    }
  }
  configuration->save(CONFIGURATION_DIR "scene.json");
}

void DebugControls::loadUniforms() {
#ifndef __EMSCRIPTEN__
  std::thread([this] {
    std::cout << "Loading uniforms" << std::endl;
    configuration->loadUniforms(CONFIGURATION_DIR "uniforms_min.json");
  }).detach();
#else
  emscripten_async_call(
      [](void* arg) {
        auto* self = static_cast<DebugControls*>(arg);
        std::cout << "Loading uniforms" << std::endl;
        self->configuration->loadUniforms(CONFIGURATION_DIR "uniforms.json");
      },
      this, 0);
#endif
}

void DebugControls::generateUniforms() {
  WaveGenerator(configuration, configuration->getApi());
}

void DebugControls::dumpUniforms() {
  configuration->dumpUniforms(CONFIGURATION_DIR "/uniforms.json");
}