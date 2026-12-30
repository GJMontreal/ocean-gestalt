#include "doctest.h"
#include "OceanApi.hpp"
#include "OceanGestaltInterface.hpp"
#include "UniformState.hpp"
#include "Wave.hpp"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

class MockContext : public AppContextInterface {
 public:
  std::unordered_map<std::string, std::shared_ptr<ShaderProgram>> shaders;
  std::vector<std::shared_ptr<Wave>> waves;
  std::shared_ptr<WaveInterface> waveInterface = std::make_shared<WaveInterface>();

  std::unordered_map<std::string, std::shared_ptr<ShaderProgram>>& getShaders() override { return shaders; }
  std::shared_ptr<ShaderProgram> getShader(const std::string&) override { return nullptr; }
  std::shared_ptr<WaveInterface> getWaveInterface() override { return waveInterface; }
  std::vector<std::shared_ptr<Wave>>& getWaves() override { return waves; }
  void setWaveParameter(const std::string&, const ApiValue&) override {}
  void setInitialUniformState(const ApiAdapter&) override {}
  void setApi(std::shared_ptr<ApiAdapter>) override {}
  std::shared_ptr<ApiAdapter> getApi() override { return nullptr; }
  void setAnimator(std::shared_ptr<UniformAnimator>) override {}
  std::shared_ptr<UniformAnimator> getAnimator() override { return nullptr; }
};

class MockApp : public OceanGestaltInterface {
 public:
  MockContext context;

  AppContextInterface& getContext() override { return context; }
  void pauseSimulation(bool) override {}
  void doOnReady(const std::function<void()>&) override {}
  void onRender(const std::function<void(float)>&) override {}
};

struct Fixture {
  std::shared_ptr<MockApp> app = std::make_shared<MockApp>();
  std::shared_ptr<UniformState> state;
  std::unique_ptr<OceanApi> api;

  Fixture(int waveCount) {
    for (int i = 0; i < waveCount; ++i)
        app->context.waves.push_back(std::make_shared<Wave>());
    state = std::make_shared<UniformState>(app->context);
    api = std::make_unique<OceanApi>(app, state);
  }
};

}  // namespace

TEST_CASE("OceanApi: wave path updates the shared Wave objects") {
  Fixture f(2);

  f.api->setValue("uniforms.waves[0].amplitude", ApiValue{2.5f});

  CHECK(f.app->context.waves[0]->amplitude.load() == doctest::Approx(2.5f));
  CHECK(f.app->context.waves[1]->amplitude.load() == doctest::Approx(0.0f));
}

TEST_CASE("OceanApi: wave sync bumps the generation counter") {
  Fixture f(1);

  int before = Wave::generation();
  f.api->setValue("uniforms.waves[0].steepness", ApiValue{0.75f});

  CHECK(Wave::generation() > before);
  CHECK(f.app->context.waves[0]->steepness.load() == doctest::Approx(0.75f));
}

TEST_CASE("OceanApi: heading path syncs direction on the shared Wave") {
  Fixture f(1);

  f.api->setValue("uniforms.waves[0].heading", ApiValue{45.0f});

  const float k = 0.7071f;
  CHECK(f.app->context.waves[0]->direction.load().x == doctest::Approx(k).epsilon(0.01));
  CHECK(f.app->context.waves[0]->direction.load().y == doctest::Approx(k).epsilon(0.01));
}