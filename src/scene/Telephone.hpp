#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <optional>
#include <vector>

namespace openhotline {

// The telephone on the last floor of Neighbors. It rings when everybody is dead.
struct Telephone {
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
  SpriteDraw arrow;
  // The player holds the receiver.
  std::vector<SpriteDraw> call;
};

struct TelephoneState {
  i32 wait = 160;
  i32 ringSteps = 0;
  bool answered = false;
  // Steps since the player has taken the receiver. Empty when he does not hold it.
  std::optional<i32> call;

  bool rings() const { return wait == 0 && !answered; }
};

}
