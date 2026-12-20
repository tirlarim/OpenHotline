#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>
#include <random>
#include <string_view>

namespace oh::gmx {

// What a scenery object's Create event chooses: its sprite, first frame, animation speed and angle.
struct CreateLook {
  // Empty keeps the sprite of the object.
  std::string_view sprite;
  f32 frame = 0;
  // Frames per step. Zero keeps the first frame.
  f32 frameSpeed = 0;
  std::optional<f32> rotation;
  // Added to the angle of the placement.
  f32 turn = 0;
  // A table can stand in a mirror image.
  glm::vec2 scale{1, 1};
  // Steps on the first frame between two runs of the animation.
  f32 pause = 0;
  // Water on the floor is half transparent.
  u32 color = 0xffffffff;
  // Broken glass lies right on the floor, under the furniture.
  std::optional<i32> depth = {};
};

// The position is a share of the room, from 0 to 1.
CreateLook createLook(std::string_view object, glm::vec2 position, std::mt19937& random);

// The offset of the half-transparent black copy in the object's Draw event.
std::optional<glm::vec2> shadowOffset(std::string_view object, bool furniture);

}
