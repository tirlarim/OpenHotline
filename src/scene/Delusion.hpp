#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <vector>

namespace openhotline {

// The third visit to the store. A man with a destroyed face lies in front of the counter, and the clerk says that he is
// not there. Then he is gone, and somebody else stands in the toilet.
struct Delusion {
  std::vector<SpriteDraw> corpse;
  std::vector<SpriteDraw> stranger;
  CollisionBox strangerBounds{};
  // Covers the whole view.
  std::vector<SpriteDraw> noise;
};

struct DelusionState {
  // What the player has heard so far.
  enum class Phase : u8 { Silence, Warning, Gurgle, Denial, Vanished, Farewell };
  Phase phase = Phase::Silence;
  // The frame of the dying man.
  f32 frame = 0;
  // Steps that the noise still covers the view.
  i32 noise = 0;

  bool vanished() const { return phase >= Phase::Vanished; }
};

}
