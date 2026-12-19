#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <optional>
#include <vector>

// The end of Deadline. A van breaks through the front door of the office. Its driver shoots and throws burning bottles
// while his men get out. When nobody is left, he gives up, and the player ends it.
namespace openhotline {

struct VanState;

struct VanArt {
  CollisionBox body{};
  // The van comes to rest almost level. This is the obstacle that it makes then.
  CollisionBox parkedBounds(const VanState& van) const;
  // With whole and with broken lights.
  std::vector<SpriteDraw> drive;
  std::vector<SpriteDraw> open;
  // Without a roof over the doors, and then with the driver at his window.
  SpriteDraw top;
  std::vector<SpriteDraw> crew;
  SpriteDraw floor;
  SpriteDraw door;
  SpriteDraw head;

  std::vector<SpriteDraw> bottle;
  CollisionBox bottleMask{};
  std::vector<SpriteDraw> burst;
  std::vector<SpriteDraw> spray;
  std::vector<SpriteDraw> flames;
  // How far the fire reaches in each frame of the burst.
  std::vector<f32> reach;
  // Whoever touches the fire runs around and falls.
  std::vector<SpriteDraw> burningWalk;
  std::vector<SpriteDraw> burningLegs;
  std::vector<SpriteDraw> burnt;

  // What the van leaves of the doors, the windows and three pillars.
  std::vector<SpriteDraw> leaf;
  std::vector<CollisionBox> leafMasks;
  SpriteDraw crushedGlass;
  SpriteDraw crushedUprightGlass;
  std::vector<SpriteDraw> pillars;

  // The driver on his feet, on his knees and below the fists of the player.
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> kneel;
  CollisionBox kneelMask{};
  std::vector<SpriteDraw> beating;
  std::vector<SpriteDraw> breaking;
  SpriteDraw corpse;
  std::vector<SpriteDraw> burning;
  SpriteDraw ash;
  // The player beside him.
  std::vector<SpriteDraw> lighter;
  // Between the pictures of this scene there is nothing but noise on the screen.
  std::vector<SpriteDraw> noise;
};

enum class VanPhase : u8 { Drive, Open, FirstMen, OtherMen, Empty, Surrender, Kneel, Beating, Breaking, Lighter, Burning };

struct VanState {
  struct Bottle {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 angle;
    f32 speed = 8;
    // The source counts the first step before the bottle moves, so it bursts at the feet of the player and not behind him.
    f32 flown = 8;
    f32 limit = 0;
  };
  struct Fire {
    glm::vec2 position;
    f32 angle;
    // The fire burns on after the burst.
    f32 frame = 0;
  };
  struct BurningMan {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 turn = 0;
    i32 life = 200;
    f32 frame = 0;
  };
  struct Leaf {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 angle;
    f32 speed = 2;
    f32 frame = 0;
  };

  glm::vec2 position;
  glm::vec2 previous;
  f32 direction = 270;
  f32 angle = 270;
  f32 previousAngle = 270;
  f32 speed = 12;
  VanPhase phase = VanPhase::Drive;
  bool dented = false;
  bool braked = false;
  bool pastPillars = false;
  f32 frame = 0;
  f32 doorAngle = 0;
  f32 headAngle = 90;
  // Steps until the next bullet or the next man.
  i32 wait = 0;
  // The men in the van, and those who have left it.
  i32 crew = 5;
  usize landed = 0;
  bool manned = false;
  bool thrown = false;
  // By the glass panels of the room.
  std::vector<bool> crushed;
  std::vector<Bottle> bottles;
  std::vector<Fire> fires;
  std::vector<BurningMan> burning;
  std::vector<Leaf> leaves;

  glm::vec2 driver{0, 0};
  glm::vec2 previousDriver{0, 0};
  i32 driverWait = 0;
  // Steps of noise on the screen. The scene stands still meanwhile.
  i32 noise = 0;
  // The driver is dead, and the player may go to his car.
  bool over = false;

  bool parked() const { return phase > VanPhase::Drive; }
  bool fights() const { return phase < VanPhase::Surrender; }
  // The player has no weapon and only walks. At first he does not even walk.
  bool calm() const { return !fights() && !over; }
  bool hidesPlayer() const { return calm() && phase >= VanPhase::Beating; }
};

}
