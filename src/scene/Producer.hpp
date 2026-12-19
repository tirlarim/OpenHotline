#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <vector>

// The end of Decadence. The producer waits downstairs in his villa, and the girl whom he held there needs help.
namespace openhotline {

struct ProducerArt {
  // Before the fight he sits in his chair behind a gate.
  SpriteDraw idle;
  SpriteDraw chair;
  SpriteDraw jacket;
  CollisionBox chairBounds;
  SpriteDraw gate;
  SpriteDraw openGate;
  CollisionBox gateBounds;

  CollisionBox mask;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> attack;
  std::vector<SpriteDraw> taunt;
  std::vector<SpriteDraw> shot;
  std::vector<SpriteDraw> rise;
  std::vector<SpriteDraw> beg;
  // The player beats him to death.
  std::vector<SpriteDraw> finish;
  SpriteDraw corpse;

  std::vector<SpriteDraw> girl;
  CollisionBox girlBounds;
  // The player with the girl in his arms.
  std::vector<SpriteDraw> carry;
  SpriteDraw arrow;
};

enum class ProducerPhase : u8 { Arrival, Greeting, Fight, Taunt, Attack, Down, Rise, Beg, Finish, Dead };
enum class GirlPhase : u8 { Waiting, Talking, Ready, Carried };

struct ProducerState {
  glm::vec2 position;
  glm::vec2 previous;
  ProducerPhase phase = ProducerPhase::Arrival;
  f32 direction = 0;
  f32 speed = 0;
  f32 frame = 0;
  // Steps until he acts.
  i32 wait = 36;
  // The third load of shot brings him down for good. After the second one the player can finish him on the floor.
  i32 strength = 2;
  bool weak = false;
  bool beaten = false;
  // He shows off after the first bullet and after the first strike since he stood up.
  i32 taunts = 0;
  std::vector<glm::vec2> path;
  usize waypoint = 0;
  // What hit him in this step.
  i32 bullets = 0;
  glm::vec2 push{0, 0};

  GirlPhase girl = GirlPhase::Waiting;
  i32 girlWait = 180;

  bool standing() const { return phase == ProducerPhase::Fight || phase == ProducerPhase::Taunt || phase == ProducerPhase::Attack; }
};

}
