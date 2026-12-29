#include "ReflectionPass.hpp"

#include "Uniforms.hpp"

#include <glm/gtc/matrix_transform.hpp>

ReflectionPass::ReflectionPass(int width, int height) : width(width), height(height) {
    init();
}

ReflectionPass::~ReflectionPass() {
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &colorTexture);
    glDeleteRenderbuffers(1, &depthRBO);
}

void ReflectionPass::init() {
    glGenTextures(1, &colorTexture);
    glBindTexture(GL_TEXTURE_2D, colorTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenRenderbuffers(1, &depthRBO);
    glBindRenderbuffer(GL_RENDERBUFFER, depthRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRBO);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ReflectionPass::beginCapture() {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width, height);
    glClearColor(0.0f, 0.05f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void ReflectionPass::endCapture(int viewportW, int viewportH) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, viewportW, viewportH);
}

void ReflectionPass::capture(const std::vector<SceneElement>& elements,
                             Skybox* skybox, const glm::mat4& projection,
                             const glm::mat4& view, float time,
                             const UniformBridge& bridge, int viewportW,
                             int viewportH) {
  glm::mat4 reflectY =
      glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, -1.0f, 1.0f));
  glm::mat4 reflectedView = view * reflectY;
  reflectionMatrix = projection * reflectedView;

#ifndef __EMSCRIPTEN__
  bridge.setMatrices(projection, reflectedView);
#endif

  beginCapture();
#ifndef __EMSCRIPTEN__
  glEnable(GL_CLIP_DISTANCE0);
#endif
  glFrontFace(GL_CW);

  Uniforms reflUniforms{.projection = projection,
                        .view = reflectedView,
                        .time = time,
                        .isReflectionPass = 1};

  skybox->draw(reflUniforms);

  for (auto& element : elements) {
    if (element.name == "waves") continue;
    if (element.drawable) {
      (*element.drawable)->draw(reflUniforms);
    }
  }

  glFrontFace(GL_CCW);
#ifndef __EMSCRIPTEN__
  glDisable(GL_CLIP_DISTANCE0);
#endif
  endCapture(viewportW, viewportH);
}
