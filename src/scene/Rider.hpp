#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <filesystem>
#include <optional>
#include <vector>

// The biker as the player. He keeps his cleaver, throws three knives, and leaves by motorcycle.
namespace oh {

struct RiderArt {
  // With the cleaver, with empty hands, and without a helmet.
  std::vector<SpriteDraw> armed;
  std::vector<SpriteDraw> unarmed;
  std::vector<SpriteDraw> bare;
  std::vector<SpriteDraw> helmet;
  std::vector<SpriteDraw> swing;
  std::vector<SpriteDraw> toss;
  // The three ways to finish somebody on the floor. The pictures of the first one have the victim in them.
  std::vector<SpriteDraw> slit;
  std::vector<SpriteDraw> chop;
  std::vector<SpriteDraw> stomp;
  SpriteDraw knife;
  CollisionBox knifeMask{};
};

inline constexpr i32 riderKnives = 3;

// A knife in the air, in a wall or on the floor. He picks it up when he walks over it.
struct RiderKnife {
  glm::vec2 position;
  glm::vec2 previous;
  f32 direction;
  f32 speed;
  f32 angle;
  f32 spin;
  // A door throws it back. After that it turns and slows down.
  bool bounced = false;
};

// It stands across the way, so he gets on from above or from below.
struct Bike {
  SpriteDraw pose;
  std::vector<SpriteDraw> mount;
  CollisionBox bounds;
  std::filesystem::path destination;
};

// The motorcycle that the biker gets on.
struct MountState {
  f32 frame = 0;
  bool fromBelow = false;
  // He still walks along it to the seat.
  bool approaches = true;
};

// The bar where his story begins. He shakes the man who brought him into it.
struct BarArt {
  glm::vec2 position;
  std::vector<SpriteDraw> shake;
  std::vector<SpriteDraw> push;
  std::vector<SpriteDraw> keeper;
};

struct BarState {
  enum class Phase : u8 { Silence, Threat, Push, Answer, Over };
  Phase phase = Phase::Silence;
  i32 wait = 60;
  f32 frame = 0;
  // The man slides over the floor and loses his mask.
  struct Keeper {
    glm::vec2 position;
    f32 speed = 3;
    f32 frame = 0;
    bool spoke = false;
  };
  std::optional<Keeper> keeper;
};

// The man who hides in the last room of the restaurant.
struct HideoutArt {
  glm::vec2 position;
  CollisionBox mask;
  std::vector<SpriteDraw> shake;
  std::vector<SpriteDraw> calm;
  std::vector<SpriteDraw> held;
};

struct HideoutState {
  enum class Phase : u8 { Hidden, Noticed, Silence, Question, Pause, Answer, Over };
  Phase phase = Phase::Hidden;
  glm::vec2 position{0, 0};
  f32 direction = 0;
  f32 frame = 0;
  i32 wait = 0;

  // The biker holds him by the collar.
  bool held() const { return phase >= Phase::Silence && phase <= Phase::Answer; }
};

// A strip of cloth in a doorway. Whoever goes through it pushes it aside.
struct Banner {
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
};

}
