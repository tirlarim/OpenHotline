#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <vector>

// The end of Vengeance. The man who runs the club waits behind the last door, and it opens only for a player who has left nobody alive.
namespace openhotline {

struct ClubOwnerArt {
  // His place, and the direction that he looks in.
  glm::vec2 position;
  f32 direction;
  std::vector<SpriteDraw> talk;
  // He steps back, falls down and begs.
  std::vector<SpriteDraw> fall;
  // The player beats him to death.
  std::vector<SpriteDraw> finish;
  SpriteDraw corpse;
};

enum class ClubOwnerPhase : u8 { Waiting, Notice, Talk, Fall, Plea, Begging, Finish, Dead };

struct ClubOwnerState {
  glm::vec2 position;
  glm::vec2 previous;
  // His feet point this way when he lies on the floor.
  f32 direction;
  ClubOwnerPhase phase = ClubOwnerPhase::Waiting;
  f32 frame = 0;
  // Steps until he speaks.
  i32 wait = 20;
  // The height of the black bars during the scene.
  f32 bars = 0;

  // The player can only look around while the man speaks and falls.
  bool holdsPlayer() const { return phase >= ClubOwnerPhase::Notice && phase <= ClubOwnerPhase::Plea; }
};

}
