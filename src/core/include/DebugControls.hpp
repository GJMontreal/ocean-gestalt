#pragma once

#include "Scene.hpp"

#include <memory>
#include <string>
#include <vector>

class Configuration;

// Debug affordances: per-element draw toggles, the on-screen HUD, the
// element cursor, and scene/uniform serialization.
class DebugControls {
 public:
  DebugControls() = default;
  DebugControls(std::shared_ptr<Configuration> configuration,
                std::vector<SceneElement>* elements);

  const SceneElement& current() const;
  void selectNextElement();

  void toggleNormalDisplay();
  void toggleWireframe();
  void toggleMesh();
  void toggleDrawTriangles();
  void toggleDrawLines();
  void toggleFloating();
  void toggleProbe();

  void showText();
  void drawText(const std::string& fpsString, int width, int height);

  void saveScene();
  void loadUniforms();
  void generateUniforms();
  void dumpUniforms();

 private:
  std::shared_ptr<Configuration> configuration;
  std::vector<SceneElement>* elements = nullptr;
  std::vector<SceneElement>::iterator cursor;

  bool showingText = false;
  double textVisibleTime = 0;
};