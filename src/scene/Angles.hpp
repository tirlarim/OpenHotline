#pragma once

#include <types/types.h>

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include <cmath>

namespace openhotline {

// GMX directions are in degrees and turn counter-clockwise on a y-down screen.
inline glm::vec2 directionVector(f32 degrees) {
  const auto angle = glm::radians(degrees);
  return {std::cos(angle), -std::sin(angle)};
}

inline f32 directionOf(glm::vec2 delta) {
  return glm::degrees(std::atan2(-delta.y, delta.x));
}

}
