#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <optional>
#include <vector>

// The end of Neighbors. A biker waits in the office of the telephone company and fights with a cleaver.
namespace openhotline {

struct BikerArt {
  glm::vec2 position;
  std::vector<SpriteDraw> computer;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> draw;
  std::vector<SpriteDraw> swing;
  std::vector<SpriteDraw> toss;
  std::vector<SpriteDraw> dodge;
  // He pulls his cleaver out of a wall, and only then a club can hit him.
  std::vector<SpriteDraw> pry;
  std::vector<SpriteDraw> rise;
  std::vector<SpriteDraw> fall;
  std::vector<SpriteDraw> crawl;
  // The player with the club, and the biker below him.
  std::vector<SpriteDraw> finish;
  std::vector<SpriteDraw> clubbed;
  SpriteDraw cleaver;
  CollisionBox pryMask{};
  // The place that he needs to stand next to his cleaver.
  CollisionBox pryRoom{};
  SpriteDraw arrow;
};

// The player finds his club here.
struct GolfBag {
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
  SpriteDraw arrow;
};

enum class BikerPhase : u8 { Computer, Entrance, Threat, Fight, Toss, Pry, Stunned, Fall, Crawl, Finish, Dead };
enum class BikerPose : u8 { Walk, Draw, Swing, Toss, Dodge };

struct Cleaver {
  glm::vec2 position;
  glm::vec2 previous;
  f32 direction;
  f32 speed = 10;
  f32 angle = 0;
  // It did not stick in the wall.
  bool bounced = false;
};

struct BikerState {
  glm::vec2 position;
  glm::vec2 previous;
  BikerPhase phase = BikerPhase::Computer;
  BikerPose pose = BikerPose::Walk;
  f32 direction = 0;
  f32 frame = 0;
  // Two hits bring him down.
  i32 energy = 2;
  // The clock of the fight counts down to his next attack.
  i32 wait = 700;
  // He circles around the player at this angle.
  f32 circle = 270;
  f32 circleStep = 1;
  i32 turnWait = 0;
  // The picture of his body during the last blow.
  f32 hurt = 0;
  std::optional<Cleaver> cleaver;
  bool tossed = false;
  f32 volume = 1;

  bool fights() const { return phase >= BikerPhase::Fight && phase <= BikerPhase::Stunned; }
  // The player cannot act while the biker comes or dies.
  bool holdsPlayer() const { return phase == BikerPhase::Entrance || phase == BikerPhase::Threat || phase == BikerPhase::Finish; }
};

}
