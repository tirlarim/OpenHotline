#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec3.hpp>

#include <random>
#include <span>
#include <vector>

namespace openhotline {

// objPalmTree: pairs of glowing palms that pass on both sides of an endless road.
class PalmRoad {
public:
  // The distance from the middle at which new palms appear.
  explicit PalmRoad(f32 start);

  void step();
  // The horizon is the middle of the road. The height is the size of a palm as it leaves the GMX view.
  void append(std::vector<SpriteDraw>& draws, std::span<const SpriteDraw> art, glm::vec2 horizon, f32 height,
              glm::vec3 color, f32 amount) const;

private:
  struct Palm {
    f32 distance;
    usize frame;
  };

  f32 start_;
  std::vector<Palm> palms_;
  i32 steps_ = 0;
  std::mt19937 random_{std::random_device{}()};
};

}
