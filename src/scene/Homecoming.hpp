#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>
#include <vector>

// The story between Deadline and the hospital: the murderer in the apartment, and the dream of the player in his coma.
namespace openhotline {

// The murderer of the girl sits on the couch and waits for the player.
struct Murderer {
  glm::vec2 position;
  // He looks for the player with this.
  CollisionBox mask;
  SpriteDraw sitting;
  SpriteDraw legs;
  SpriteDraw aiming;
  SpriteDraw head;
  // The girl in the bathroom.
  glm::vec2 girl{0, 0};
};

struct MurderState {
  enum class Phase : u8 { Waiting, Talking, Shooting };
  Phase phase = Phase::Waiting;
  f32 angle = 270;
  // Steps until the next shot. He takes aim before the first one.
  i32 wait = 40;
  bool girlMet = false;
};

// How the player lies on the floor after the murder. He finds himself there in his dream.
struct Fallen {
  glm::vec2 position{264, 256};
  f32 angle = 0;
  f32 side = 1;
};

// The apartment as the player dreams it, with his hospital bed behind a door.
struct ComaArt {
  // The man who talks for the last time.
  std::vector<SpriteDraw> speaker;
  CollisionBox mask;
  std::vector<SpriteDraw> legs;
  // On the way to his bed the player turns into the patient. Then his head bursts.
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> burst;
};

struct ComaState {
  enum class Phase : u8 { Arrival, Talking, Awake, Patient, Bursting, Dead };
  Phase phase = Phase::Arrival;
  f32 frame = 0;
  i32 wait = 0;
  Fallen body;

  bool patient() const { return phase >= Phase::Patient; }
  // Nobody controls the player any more.
  bool ends() const { return phase >= Phase::Bursting; }
};

}
