#pragma once

#include "Shader.hpp"

#include <glm/glm.hpp>

#include <functional>
#include <memory>
#include <vector>

class Configuration;

// Evaluates the GPU wave shader at consumer query points and reads the
// results back to the CPU, so buoyancy and camera bobbing ride the same
// surface that is rendered.
class WaveProbePass {
 public:
  static constexpr int NUM_SLOTS = 32;

  explicit WaveProbePass(std::shared_ptr<Configuration> configuration);
  ~WaveProbePass();

  // Reserve a slot. The provider is called every frame to supply the
  // query position. Returns -1 when all slots are taken.
  int addSlot(std::function<glm::vec2()> positionProvider);

  // Upload wave and gust state, draw the probe texture, read it back.
  void render(float time);

  bool enabled() const { return enabled_; }
  void setEnabled(bool e) { enabled_ = e; }
  bool available() const { return ok && enabled_; }

  glm::vec3 displacement(int slot) const;
  glm::vec3 normal(int slot) const;

 private:
  void init();
  void uploadGust();

  std::shared_ptr<Configuration> configuration;
  std::shared_ptr<ShaderProgram> program;
  GLuint fbo = 0;
  GLuint texture = 0;
  GLuint vao = 0;
  bool ok = false;
  bool enabled_ = true;
  std::vector<std::function<glm::vec2()>> providers;
  std::vector<float> data;  // NUM_SLOTS * 2 rows * 4 floats
};