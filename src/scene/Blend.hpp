#pragma once

#include <types/types.h>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <cmath>

// Motion between two steps, for drawing.
namespace oh {

// The fastest regular movement is a thrown weapon at 8 pixels per step. Anything above this limit is a jump,
// such as the start of an execution or an enemy standing up beside a wall, and must not slide.
inline constexpr f32 jumpDistance = 10.0F;

inline glm::vec2 blendPosition(glm::vec2 from, glm::vec2 to, f32 amount) {
  return glm::distance(from, to) > jumpDistance ? to : glm::mix(from, to, amount);
}

inline f32 blendDirection(f32 from, f32 to, f32 amount) {
  return to - std::remainder(to - from, 360.0F) * (1 - amount);
}

}
