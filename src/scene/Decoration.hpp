#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>
#include <vector>

namespace oh {

// Scenery that moves in place, such as fire and laundry.
struct Decoration {
  std::vector<SpriteDraw> frames;
  f32 firstFrame;
  f32 frameSpeed;
  std::optional<glm::vec2> shadow;
  // Steps on the first frame between two runs of the animation.
  f32 pause = 0;
  // A surveillance camera turns from side to side and starts at this step of its tour.
  std::optional<i32> tour = {};
  // He breathes out smoke at the end of the animation.
  bool smokes = false;
  // It floats in the pool and turns back at its edge.
  struct Drift {
    glm::vec2 velocity;
    CollisionBox area;
  };
  std::optional<Drift> drift = {};
};

// The picture of this step.
void appendDecoration(std::vector<SpriteDraw>& draws, const Decoration& decoration, i32 ticks);

}
