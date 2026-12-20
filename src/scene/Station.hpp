#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>
#include <vector>

// The police station of Assault: the gates that find metal, the chief, and the man in the cell.
namespace openhotline {

// objMetalDetector. It rings for a while after somebody has carried metal through it.
struct MetalDetector {
  SpriteDraw gate;
  std::vector<SpriteDraw> alarm;
  CollisionBox bounds;
};

// The third floor. The murderer of the girl sits behind a door that needs a key.
struct Prison {
  SpriteDraw keys;
  CollisionBox keysBounds{};
  SpriteDraw files;
  CollisionBox filesBounds{};
  // The place of the cell door in the list of doors.
  usize door = 0;
  std::vector<SpriteDraw> unlock;
  // The place to the right of this corner and above it.
  glm::vec2 cell{0, 0};
  glm::vec2 prisoner{0, 0};
  CollisionBox prisonerMask{};
  std::vector<SpriteDraw> walk;
  // He lies on the floor after a blow or after a shot, and then the player kills him.
  SpriteDraw beaten;
  SpriteDraw shot;
  std::vector<SpriteDraw> strangle;
  std::vector<SpriteDraw> dead;
  SpriteDraw arrow;
};

enum class PrisonerPhase : u8 { Pacing, Excuses, Standing, Falling, Confession, Lying, Strangled, Dead };

struct PrisonState {
  // The chief speaks to his men while the player waits in the elevator.
  enum class Chief : u8 { Arrival, Speech, Over };
  Chief chief = Chief::Arrival;
  // Steps until the next thing happens.
  i32 wait = 40;
  bool keysTaken = false;
  bool filesTaken = false;
  // The frame of the player who unlocks the cell.
  std::optional<f32> unlocking;
  PrisonerPhase phase = PrisonerPhase::Pacing;
  glm::vec2 prisoner{0, 0};
  f32 direction = 180;
  f32 speed = 0.5F;
  // He goes to the left, or turns to that side.
  bool leftward = true;
  f32 frame = 0;
  bool wasShot = false;
  // The bullets that hit him in the last step, and their direction.
  i32 bullets = 0;
  f32 push = 0;

  // He has told the player about the files.
  bool filesKnown() const { return phase >= PrisonerPhase::Confession; }
};

struct WalkRoom;
struct WalkRoomState;

// The prisoner stops a bullet of the player, but only after he has made his excuses.
bool hitPrisoner(const WalkRoom& room, WalkRoomState& state, const CollisionShape& shape, f32 direction);

}
