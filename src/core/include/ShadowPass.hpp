#pragma once
#include <GL/glew.h>

#include "Scene.hpp"
#include "UniformBridge.hpp"

#include <glm/glm.hpp>
#include <vector>

class ShadowPass {
 public:
  ShadowPass(int size);
  ~ShadowPass();

  void capture(const std::vector<SceneElement>& elements,
               const glm::vec3& lightPosition, float halfSize, float time,
               const UniformBridge& bridge, int viewportW, int viewportH);

  const glm::mat4& getLightSpaceMatrix() const { return lightSpaceMatrix; }
  GLuint getDepthTextureID() const { return depthTexture; }

 private:
  int size;
  GLuint fbo = 0;
  GLuint depthTexture = 0;
  glm::mat4 lightSpaceMatrix = glm::mat4(1.0f);

  void init();
  void beginCapture();
  void endCapture(int viewportW, int viewportH);
};