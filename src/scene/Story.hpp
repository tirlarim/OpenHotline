#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <bitset>
#include <vector>

namespace openhotline {

// objLight: a colored spotlight in a dark room. The story switches it on and off.
struct RoomLight {
  glm::vec2 position;
  glm::vec3 color;
  f32 radius;
};

struct LightState {
  f32 strength = 0;
  f32 target = 0;
};

enum class PackageState : u8 { Closed, Open, Empty };

// What the player can read at home: the newsletter of the second day, newspaper cuttings of the later ones, and at last the files of the police.
enum class HomeNote : u8 { Newsletter, SixBodies, Monster, Massacre, Producer, Bomb, MaskMurders, ShootOut, PoliceFiles };

// A room where the player follows somebody's words: the tutorial and the dream.
struct StoryState {
  i32 stage = 0;
  // Steps until the next words.
  i32 wait = 0;
  // Steps with the skip button down.
  i32 skip = 0;
  // One for each light of the room.
  std::vector<LightState> lights;
  // The man in the tutorial turns to the player.
  f32 speakerAngle = 270;
  bool over = false;
  // The apartment: the new message, the call that is heard now, and the package.
  bool machineOn = true;
  bool onPhone = false;
  i32 phoneSteps = 0;
  PackageState package = PackageState::Closed;
  // By the order of the notes in the room.
  std::bitset<4> notesRead;
  // The store and the pizza shop: the clerk has spoken, and his gift is gone.
  bool greeted = false;
  bool giftTaken = false;
  // Now and then three men threaten a fourth one in front of the second store. He is dead when the player comes out.
  enum class Threat : u8 { None, Present, Over };
  Threat threat = Threat::None;
  // The frame of the man in the sewer.
  f32 pose = 0;
  // Steps since the barkeeper began to mix the drink.
  i32 serveSteps = 0;
  // First the dead man speaks, and after a short silence his dog.
  enum class DeadMan : u8 { Silent, Spoke, Over };
  DeadMan deadMan = DeadMan::Silent;
  i32 dogWait = 20;
  // The dead man of this room has said what he thinks of the player.
  bool corpseMet = false;
};

// Light at a point of the view. Everything else in a dark room stays almost black.
struct ViewLight {
  glm::vec2 position;
  f32 radius;
  glm::vec3 color;
  // The lights of people and the lights of the room flicker in different ways.
  bool person;
  // The color changes to this one at the edge.
  glm::vec3 edge{0, 0, 0};
  // This one does not flicker.
  bool steady = false;
};

// A triangle of light. The color of the first corner changes to another one at the far side.
struct ViewBeam {
  std::array<glm::vec2, 3> corners;
  glm::vec3 color;
  glm::vec3 end;
};

}
