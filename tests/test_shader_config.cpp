#include "doctest.h"

#include "asset.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

// Shader names the renderer requests via Configuration::getShader. This list
// cannot be derived at test time (the call sites are scattered string
// literals), so it is maintained by hand. Keep it in sync with getShader()
// usage across src/.
const std::vector<std::string> kRequiredShaders = {
    "drawable_mesh",   "drawable_normal", "gltf_wireframe",
    "mesh_shader",     "model_gltf_pbr", "normal_shader",
    "skybox",          "text",            "wave_probe",
    "wireframe_shader",
};

nlohmann::json loadShaderConfig() {
  std::ifstream f(std::string(CONFIGURATION_DIR) + "shader.json");
  REQUIRE(f.is_open());
  return nlohmann::json::parse(f);
}

}  // namespace

TEST_CASE("shader.json defines every shader the renderer requests") {
  auto j = loadShaderConfig();
  for (const auto& name : kRequiredShaders) {
    CHECK(j.contains(name));
  }
}

TEST_CASE("every shader entry references shader files that exist") {
  auto j = loadShaderConfig();
  std::filesystem::path dir(SHADER_DIR);
  for (auto it = j.begin(); it != j.end(); ++it) {
    const std::string& name = it.key();
    const auto& entry = it.value();
    for (const char* stage : {"vertex", "fragment", "geometry"}) {
      if (!entry.contains(stage)) continue;
      auto path = dir / entry[stage].get<std::string>();
      INFO("shader: " << name << " " << stage << ": " << path.string());
      CHECK(std::filesystem::exists(path));
    }
  }
}