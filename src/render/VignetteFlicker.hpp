#pragma once
#include "ShaderTypes.h"
#include "scene/GmxScene.hpp"
#include <types/types.h>
#include <optional>
#include <random>
#include <vector>

namespace oh {

// The dark blue edge of the picture. GMX subtracts a circle with a new random radius and tint in every step.
class VignetteFlicker {
public:
  static constexpr usize segments = 48;
  static constexpr usize vertexCount = segments * 3;

  void append(std::vector<SpriteVertex>& vertices, const SceneVignette& vignette, u64 step);

private:
  f32 radius_ = 0;
  f32 tint_ = 0;
  std::optional<u64> step_;
  std::mt19937 random_{std::random_device{}()};
};

}
