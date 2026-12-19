#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <filesystem>
#include <vector>

namespace openhotline {

// objElevator: a cabin with one door that leads to the same cabin on another floor.
struct Elevator {
  SpriteDraw floor;
  // From the closed door to the open one.
  std::vector<SpriteDraw> cabin;
  // The player rides when he touches the floor of the cabin.
  CollisionBox inside;
  // The closed door is in the way of everybody.
  CollisionBox gate;
  std::filesystem::path destination;
  // How far the cabin lies from here on the other floor.
  glm::vec2 shift;
  SpriteDraw arrow;
};

struct ElevatorState {
  // The door of a cabin that has just arrived stays closed for this long.
  static constexpr i32 arrivalWait = 80;
  static constexpr f32 openFrame = 6;

  f32 frame = 0;
  i32 wait = arrivalWait;

  bool open() const { return frame >= openFrame * 0.5F; }
};

}
