#pragma once

#include "Camera.hpp"
#include "Drawable.hpp"
#include "Light.hpp"
#include "Moveable.hpp"
#include "Skybox.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

using OptionalMoveable = std::optional<std::shared_ptr<MoveableInterface>>;
using OptionalDrawable = std::optional<std::shared_ptr<Drawable>>;

struct SceneElement {
  std::string name;
  OptionalDrawable drawable;
  OptionalMoveable moveable;
};

struct Scene {
  std::vector<SceneElement> elements;
  std::shared_ptr<Camera> camera;
  std::shared_ptr<Light> light;
  std::shared_ptr<Skybox> skybox;
};