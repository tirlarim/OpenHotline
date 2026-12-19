#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

namespace openhotline {

struct WalkRoom;
struct WalkRoomState;

// A drop of boiling water in the air. It burns the enemy whom it hits.
struct WaterDrop {
  glm::vec2 position;
  glm::vec2 previous;
  f32 direction;
  // Pixels until it falls on the floor.
  f32 range;
  usize frame;
};

// The player empties the pot in front of himself.
void pourWater(const WalkRoom& room, glm::vec2 player, f32 direction, WalkRoomState& state);
void stepWater(const WalkRoom& room, WalkRoomState& state);

}
