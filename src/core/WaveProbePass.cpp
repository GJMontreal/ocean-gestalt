#include "WaveProbePass.hpp"

#include "Configuration.hpp"
#include "Shader.hpp"
#include "Utilities.hpp"
#include "Wave.hpp"
#include "glError.hpp"

#include <cmath>
#include <iostream>

#ifdef __EMSCRIPTEN__
#include <emscripten/html5_webgl.h>
#endif

namespace {
constexpr int TEXTURE_WIDTH = WaveProbePass::NUM_SLOTS;
constexpr int TEXTURE_HEIGHT = 2;
constexpr int MAX_WAVES = 10;

// WebGL2 leaves 32-bit float textures non-color-renderable until this
// extension is enabled on the context.
bool enableFloatTargets() {
#ifdef __EMSCRIPTEN__
  return emscripten_webgl_enable_extension(
      emscripten_webgl_get_current_context(), "EXT_color_buffer_float");
#else
  return true;
#endif
}
}  // namespace

WaveProbePass::WaveProbePass(std::shared_ptr<Configuration> configuration)
    : configuration(configuration) {
  init();
}

WaveProbePass::~WaveProbePass() {
  if (fbo != 0) glDeleteFramebuffers(1, &fbo);
  if (texture != 0) glDeleteTextures(1, &texture);
  if (vao != 0) glDeleteVertexArrays(1, &vao);
}

void WaveProbePass::init() {
  program = configuration->getShader("wave_probe");
  if (!program) {
    std::cout << "Wave probe: no wave_probe shader program, probe disabled"
              << std::endl;
    return;
  }

  if (!enableFloatTargets()) {
    std::cout << "Wave probe: EXT_color_buffer_float unavailable, probe "
                 "disabled"
              << std::endl;
    return;
  }

  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, TEXTURE_WIDTH, TEXTURE_HEIGHT, 0,
               GL_RGBA, GL_FLOAT, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);

  glGenFramebuffers(1, &fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         texture, 0);
  ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  glBindFramebuffer(GL_FRAMEBUFFER, 0);

  glGenVertexArrays(1, &vao);

  data.resize(TEXTURE_WIDTH * TEXTURE_HEIGHT * 4, 0.0f);

  if (!ok) {
    std::cout << "Wave probe: float framebuffer incomplete, falling back to "
                 "CPU waves"
              << std::endl;
  }
  std::cout << "Wave probe: " << (ok ? "active" : "disabled") << std::endl;
  glCheckError(__FILE__, __LINE__, "wave probe init");
}

int WaveProbePass::addSlot(std::function<glm::vec2()> positionProvider) {
  if (static_cast<int>(providers.size()) >= NUM_SLOTS) {
    return -1;
  }
  providers.push_back(std::move(positionProvider));
  return static_cast<int>(providers.size()) - 1;
}

void WaveProbePass::render(float time) {
  if (!ok || !enabled_ || providers.empty()) {
    return;
  }

  program->activate();

  auto& waves = configuration->getWaves();
  int waveCount =
      std::min(static_cast<int>(waves.size()), MAX_WAVES);
  for (int i = 0; i < waveCount; i++) {
    const auto& wave = waves[i];
    program->setUniform(string_format("waves[%i].amplitude", i),
                        wave->amplitude.load());
    program->setUniform(string_format("waves[%i].steepness", i),
                        wave->steepness.load());
    program->setUniform(string_format("waves[%i].wavelength", i),
                        wave->wavelength.load());
    program->setUniform(string_format("waves[%i].phase", i), wave->phase.load());
    program->setUniform(string_format("waves[%i].direction", i),
                        glm::vec3(wave->direction.load(), 0));
  }

  uploadGust();

  program->setUniform("time", time);

  int count = std::min(static_cast<int>(providers.size()), NUM_SLOTS);
  for (int i = 0; i < count; i++) {
    program->setUniform(string_format("probePos[%i]", i), providers[i]());
  }
  program->setUniform("probeCount", count);

  GLint viewport[4];
  glGetIntegerv(GL_VIEWPORT, viewport);
  GLboolean depthTest = GL_FALSE;
  glGetBooleanv(GL_DEPTH_TEST, &depthTest);
  GLboolean blending = GL_FALSE;
  glGetBooleanv(GL_BLEND, &blending);
  GLfloat clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
  glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);

  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glViewport(0, 0, TEXTURE_WIDTH, TEXTURE_HEIGHT);
  glClear(GL_COLOR_BUFFER_BIT);
  glBindVertexArray(vao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glReadPixels(0, 0, TEXTURE_WIDTH, TEXTURE_HEIGHT, GL_RGBA, GL_FLOAT,
               data.data());
  glBindVertexArray(0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);

  glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
  if (depthTest) glEnable(GL_DEPTH_TEST);
  if (blending) glEnable(GL_BLEND);
  glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

  program->deactivate();

  glCheckError(__FILE__, __LINE__, "wave probe render");
}

void WaveProbePass::uploadGust() {
  auto mesh = configuration->getShader("mesh_shader");
  if (!mesh) {
    return;
  }
  GLuint handle = mesh->getHandle();

  auto getFloat = [&](const char* name) {
    GLint loc = glGetUniformLocation(handle, name);
    if (loc < 0) return 0.0f;
    float v = 0.0f;
    glGetUniformfv(handle, loc, &v);
    return v;
  };
  auto getVec3 = [&](const char* name) {
    GLint loc = glGetUniformLocation(handle, name);
    glm::vec3 v(0.0f);
    if (loc >= 0) {
      float buf[3] = {0.0f, 0.0f, 0.0f};
      glGetUniformfv(handle, loc, buf);
      v = glm::vec3(buf[0], buf[1], buf[2]);
    }
    return v;
  };

  program->setUniform("gust.direction", getVec3("gust.direction"));
  program->setUniform("gust.speed", getFloat("gust.speed"));
  program->setUniform("gust.scale", getFloat("gust.scale"));
  program->setUniform("gust.strength", getFloat("gust.strength"));
}

glm::vec3 WaveProbePass::displacement(int slot) const {
  if (slot < 0 || slot >= NUM_SLOTS) {
    return glm::vec3(0.0f);
  }
  const float* p = &data[slot * 4];
  glm::vec3 v(p[0], p[1], p[2]);
  return (std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z)) ? v : glm::vec3(0.0f);
}

glm::vec3 WaveProbePass::normal(int slot) const {
  if (slot < 0 || slot >= NUM_SLOTS) {
    return glm::vec3(0.0f, 1.0f, 0.0f);
  }
  const float* p = &data[(NUM_SLOTS + slot) * 4];
  glm::vec3 v(p[0], p[1], p[2]);
  return (std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z)) ? v : glm::vec3(0.0f, 1.0f, 0.0f);
}