#include "ShadowPass.hpp"

#include "Uniforms.hpp"

#include <glm/gtc/matrix_transform.hpp>

ShadowPass::ShadowPass(int size) : size(size) {
    init();
}

ShadowPass::~ShadowPass() {
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &depthTexture);
}

void ShadowPass::init() {
    glGenTextures(1, &depthTexture);
    glBindTexture(GL_TEXTURE_2D, depthTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0,
                 GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
#ifdef __EMSCRIPTEN__
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
#else
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
#endif
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture, 0);
#ifdef __EMSCRIPTEN__
    GLenum drawBuffers[] = { GL_NONE };
    glDrawBuffers(1, drawBuffers);
#else
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
#endif
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ShadowPass::beginCapture() {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, size, size);
    glClear(GL_DEPTH_BUFFER_BIT);
}

void ShadowPass::endCapture(int viewportW, int viewportH) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, viewportW, viewportH);
}

void ShadowPass::capture(const std::vector<SceneElement>& elements,
                         const glm::vec3& lightPosition, float halfSize,
                         float time, const UniformBridge& bridge,
                         int viewportW, int viewportH) {
  glm::mat4 lightProj =
      glm::ortho(-halfSize, halfSize, -halfSize, halfSize, 0.1f, 50.0f);
  glm::mat4 lightView =
      glm::lookAt(lightPosition, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
  lightSpaceMatrix = lightProj * lightView;

#ifndef __EMSCRIPTEN__
  bridge.setMatrices(lightProj, lightView);
#endif

  beginCapture();
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(2.0f, 4.0f);

  Uniforms shadowUniforms{.projection = lightProj, .view = lightView, .time = time};
  for (auto& element : elements) {
    if (element.name == "waves" || element.name == "camera") continue;
    if (element.drawable) {
      (*element.drawable)->draw(shadowUniforms);
    }
  }

  glDisable(GL_POLYGON_OFFSET_FILL);
  endCapture(viewportW, viewportH);
}
