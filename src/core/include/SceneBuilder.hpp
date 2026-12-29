#pragma once

#include "Scene.hpp"

#include <memory>

class Configuration;

class SceneBuilder {
 public:
  explicit SceneBuilder(std::shared_ptr<Configuration> configuration);
  Scene build();

 private:
  std::shared_ptr<Configuration> configuration;
  Scene scene;

  void addCamera();
  void addLight();
  void addOcean();
  void addSceneModels();
};