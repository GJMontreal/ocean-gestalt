#include "SceneBuilder.hpp"

#include "Configuration.hpp"
#include "asset.hpp"
#include "GltfModel.hpp"
#include "Ocean.hpp"
#include "Prop.hpp"
#include "WaveProbePass.hpp"

#include <string>

SceneBuilder::SceneBuilder(std::shared_ptr<Configuration> configuration)
    : configuration(configuration) {}

Scene SceneBuilder::build() {
  addCamera();
  addLight();
  addOcean();
  addSceneModels();
  scene.skybox = std::make_shared<Skybox>(configuration);
  return scene;
}

void SceneBuilder::addCamera() {
  scene.camera = configuration->camera;
  scene.camera->setConfiguration(configuration);
  scene.camera->getMoveable().movementSpeed = 10.f;
  scene.camera->getMoveable().setIsFloating(true);
  if (configuration->waveProbe) {
    scene.camera->probeSlot = configuration->waveProbe->addSlot(
        [camera = scene.camera]() -> glm::vec2 {
          return glm::vec2(camera->getPosition().x, camera->getPosition().z);
        });
  }
  scene.elements.emplace_back(
      SceneElement{"camera", std::nullopt, scene.camera});
}

void SceneBuilder::addLight() {
  scene.light =
      std::make_shared<Light>(configuration->lightPosition, configuration);
  configuration->light = scene.light;

  auto lightDrawable = scene.light->getDrawable();
  lightDrawable->setShader(configuration->getShader("drawable_mesh"));
  lightDrawable->setIfShouldDrawMesh(false);
#ifndef __EMSCRIPTEN__
  lightDrawable->setNormalShader(configuration->getShader("drawable_normal"));
#endif

  scene.elements.emplace_back(
      SceneElement{"light", lightDrawable, scene.light});
}

void SceneBuilder::addOcean() {
  auto ocean = std::make_shared<Ocean>(configuration);
  ocean->setIfShouldDrawMesh(true);
  ocean->setIfShouldDrawLines(true);
  ocean->setIfShouldDrawWireframe(false);
  scene.elements.emplace_back(SceneElement{"waves", ocean, std::nullopt});
}

void SceneBuilder::addSceneModels() {
  for (auto& cfg : configuration->sceneModels) {
    auto mesh = std::make_shared<GltfModel>(
        std::string(MODEL_DIR) + cfg.file, cfg.position, configuration);
    mesh->setIfShouldDrawMesh(true);
    mesh->setScale(cfg.scale);
    mesh->setRotation(cfg.rotation);
    if (!cfg.shader.empty()) {
      if (auto shader = configuration->getShader(cfg.shader))
        mesh->setMeshShader(shader);
    }
#ifndef __EMSCRIPTEN__
    mesh->setNormalShader(configuration->getShader("drawable_normal"));
#endif

    auto prop = std::make_shared<Prop>(mesh, cfg.position, configuration);
    prop->getMoveable().setIsFloating(cfg.floating);
    prop->getMoveable().setIsTethered(cfg.tethered);
    prop->setRightingWeight(cfg.rightingWeight);
    prop->setSpinParameters(cfg.spinTorqueScale, cfg.angularDamping,
                            cfg.torsionalStiffness);

    if (cfg.waterlineBias.has_value())
      mesh->setUniformOverride("waterlineBias", *cfg.waterlineBias);
    if (cfg.waterlineWidth.has_value())
      mesh->setUniformOverride("waterlineWidth", *cfg.waterlineWidth);
    if (cfg.waterlineStrength.has_value())
      mesh->setUniformOverride("waterlineStrength", *cfg.waterlineStrength);
    if (cfg.waterlineNoise.has_value())
      mesh->setUniformOverride("waterlineNoise", *cfg.waterlineNoise);
    if (cfg.wetStrength.has_value())
      mesh->setUniformOverride("wetStrength", *cfg.wetStrength);

    scene.elements.emplace_back(SceneElement{cfg.name, mesh, prop});
  }
}