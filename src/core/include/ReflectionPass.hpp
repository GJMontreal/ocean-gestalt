#pragma once
#include <GL/glew.h>

#include "Scene.hpp"
#include "Skybox.hpp"
#include "UniformBridge.hpp"

#include <glm/glm.hpp>
#include <vector>

class ReflectionPass {
 public:
  ReflectionPass(int width, int height);
  ~ReflectionPass();

  void capture(const std::vector<SceneElement>& elements, Skybox* skybox,
               const glm::mat4& projection, const glm::mat4& view, float time,
               const UniformBridge& bridge, int viewportW, int viewportH);

  const glm::mat4& getReflectionMatrix() const { return reflectionMatrix; }
  GLuint getTextureID() const { return colorTexture; }

 private:
  int width;
  int height;
  GLuint fbo = 0;
  GLuint colorTexture = 0;
  GLuint depthRBO = 0;
  glm::mat4 reflectionMatrix = glm::mat4(1.0f);

  void init();
  void beginCapture();
  void endCapture(int viewportW, int viewportH);
};