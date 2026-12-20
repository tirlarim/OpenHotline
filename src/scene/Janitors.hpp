#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <optional>
#include <vector>

// The last chapter of the biker: the house of the two janitors, their computer, and the sewer below it.
namespace oh {

// objJanitorNotice and objJanitorFlee: he cleans the hall, sees the biker and runs away.
struct CleanerArt {
  glm::vec2 position;
  std::vector<SpriteDraw> clean;
  // It stays there, and nobody walks through it.
  SpriteDraw mop;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  CollisionBox mask;
};

struct CleanerState {
  enum class Phase : u8 { Cleans, Smirks, Flees, Gone };
  Phase phase = Phase::Cleans;
  glm::vec2 position{0, 0};
  glm::vec2 previous{0, 0};
  f32 speed = 0.5F;
  f32 frame = 0;
  // Steps until the view goes back to the biker, and then until he can move again.
  i32 wait = 60;

  bool holdsPlayer() const { return phase == Phase::Smirks || phase == Phase::Flees; }
};

// objJanitorComputer
struct TerminalArt {
  // The middle of the desk, and the place of the biker in front of it.
  glm::vec2 position;
  glm::vec2 seat;
  CollisionBox touch;
  std::vector<SpriteDraw> typing;
  SpriteDraw arrow;
};

struct TerminalState {
  // Steps since he began to type. Empty while he does something else.
  std::optional<i32> steps;
  bool spoke = false;
  // He has tried it once.
  bool used = false;
};

// objJanitor, objJanitorDennisDie and objBikerKillJonatan
struct JanitorsArt {
  struct Place {
    glm::vec2 position;
    // This one begins to talk. Both of them answer.
    bool speaks;
  };
  std::vector<Place> places;
  std::vector<SpriteDraw> walk;
  // The second one shows what he thinks of the biker.
  std::vector<SpriteDraw> finger;
  std::vector<SpriteDraw> fall;
  std::vector<SpriteDraw> finish;
  CollisionBox mask;
};

struct JanitorsState {
  enum class Phase : u8 { Waiting, Talking, Over };
  Phase phase = Phase::Waiting;
  struct Man {
    glm::vec2 position;
    bool speaks;
    f32 direction = 90;
    bool gone = false;
  };
  std::vector<Man> men;
  f32 fingerFrame = 0;
  // The first one slides over the floor and bleeds when he lies still.
  struct Body {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 speed = 2;
    f32 frame = 0;
    bool bled = false;
  };
  std::optional<Body> body;
  // The biker himself is in these pictures until the second one lies on the floor.
  struct Finish {
    glm::vec2 position;
    f32 direction;
    f32 frame = 0;
    bool bled = false;
    bool over = false;
  };
  std::optional<Finish> finish;

  bool holdsPlayer() const { return phase == Phase::Talking || (finish && !finish->over); }
};

}
