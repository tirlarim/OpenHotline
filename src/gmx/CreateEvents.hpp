#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>
#include <random>
#include <string_view>

namespace openhotline::gmx {

// What a scenery object's Create event chooses: its sprite, first frame, animation speed and angle.
struct CreateLook {
  // Empty keeps the sprite of the object.
  std::string_view sprite;
  f32 frame = 0;
  // Frames per step. Zero keeps the first frame.
  f32 frameSpeed = 0;
  std::optional<f32> rotation;
};

CreateLook createLook(std::string_view object, std::mt19937& random);

// The offset of the half-transparent black copy in the object's Draw event.
std::optional<glm::vec2> shadowOffset(std::string_view object);

}
