#pragma once

#include <glm/glm.hpp>

class UniformBridge {
 public:
  UniformBridge() = default;

#ifndef __EMSCRIPTEN__
  void init();
  void setMatrices(const glm::mat4& projection, const glm::mat4& view) const;
#endif

 private:
#ifndef __EMSCRIPTEN__
  unsigned int uboMatrices = 0;
#endif
};