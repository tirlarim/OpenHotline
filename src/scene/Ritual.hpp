#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

// The end of Highball. Two men chant at a pentagram in the middle of the bowling alley, behind a door that never opens.
// When everybody else is dead, one of them has heard something.
namespace oh {

struct Ritual {
  // The view goes there while they speak.
  glm::vec2 victim;
};

enum class RitualPhase : u8 { Waiting, Chant, Question, Scolding, Over };

struct RitualState {
  RitualPhase phase = RitualPhase::Waiting;
  // Steps until the next of them speaks.
  i32 wait = 0;

  // The player can only look around while they speak.
  bool holdsPlayer() const { return phase != RitualPhase::Waiting && !over(); }
  bool over() const { return phase == RitualPhase::Over; }
};

}
