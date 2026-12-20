#pragma once

#include "Collision.hpp"
#include "Conversation.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

// The hospital of Trauma. The player has no weapon there and must not be seen.
namespace openhotline {

// A doctor who walks along the walls, or a policeman who reads a newspaper.
struct StaffPost {
  glm::vec2 position;
  f32 direction;
  bool police;
};

struct Keycard {
  SpriteDraw card;
  CollisionBox bounds;
};

// The player climbs out of this window, goes down the wall and comes back in at the lower one.
struct WardWindow {
  CollisionBox touch;
  SpriteDraw window;
  SpriteDraw sill;
  std::vector<SpriteDraw> casement;
  SpriteDraw arrow;
  glm::vec2 start;
  std::vector<SpriteDraw> climbOut;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> climbIn;
};

// Two leaves that slide apart for the player.
struct SlidingDoors {
  std::vector<SpriteDraw> frames;
  // The closed doors.
  CollisionBox bounds;

  // Where the leaves are in this frame.
  std::array<CollisionBox, 2> leaves(usize frame) const;
};

// The doctor and the policeman beside the bed.
struct BedsideTalk {
  std::vector<SpriteDraw> doctor;
  std::vector<SpriteDraw> police;
};

struct HospitalArt {
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> headache;
  std::vector<SpriteDraw> unlock;

  CollisionBox staffMask;
  std::vector<SpriteDraw> doctorWalk;
  std::vector<SpriteDraw> doctorLegs;
  std::vector<SpriteDraw> doctorPoint;
  std::vector<SpriteDraw> policeRead;
  std::vector<SpriteDraw> policePoint;
  std::vector<StaffPost> staff;

  std::vector<SpriteDraw> noise;
  SpriteDraw arrow;
  std::optional<Keycard> keycard;
  std::optional<usize> lockedDoor;
  std::optional<WardWindow> window;
  std::optional<SlidingDoors> exit;
  std::optional<BedsideTalk> talk;
};

struct StaffState {
  glm::vec2 position;
  f32 direction;
  f32 frame = 0;
  bool police = false;
  // He has seen the player and points at him.
  bool alarmed = false;
  // A policeman looks over his newspaper now and then. Steps until he changes his mind.
  bool looksUp = false;
  i32 wait = 100;
};

// What the player sees twice: two copies of the picture in their own colors, which float around.
struct DoubleVision {
  struct Ghost {
    glm::vec2 offset{0, 0};
    // A hue of GameMaker, from 0 to 255.
    f32 hue = 0;
  };
  std::array<Ghost, 2> ghosts{Ghost{.hue = 0}, Ghost{.hue = 155}};
  // From 0.1 for somebody who rests to 1.25, where the headache begins.
  f32 dizziness = 0.1F;
};

// The same for drawing.
struct DizzyView {
  struct Ghost {
    glm::vec2 offset;
    glm::vec3 color;
  };
  std::array<Ghost, 2> ghosts;
  f32 dizziness;
};

struct HospitalState {
  DoubleVision vision;
  std::vector<StaffState> staff;
  f32 walkFrame = 0;
  // The frame of the headache and of opening the door with the card.
  std::optional<f32> headache;
  std::optional<f32> unlocking;
  f32 shake = 0;
  bool hasCard = false;
  // The player climbs, goes along the wall and climbs back.
  enum class WindowPhase : u8 { Closed, Out, Along, In, Open };
  WindowPhase window = WindowPhase::Closed;
  f32 windowFrame = 0;
  i32 windowSteps = 0;
  f32 exitFrame = 0;
  // Steps until the elevator goes down with the player.
  i32 boardingWait = 15;
  // Who has found the player outside of his room.
  std::optional<usize> witness;
  // Nobody notices him for a moment after he has been sent back.
  i32 mercy = 0;
  // The game remembers this moment.
  bool checkpoint = false;
  i32 checkpointWait = 2;
  // The words that the doctor and the policeman have said, and the steps until the next ones.
  usize words = 0;
  i32 wordWait = 40;
  std::array<f32, 2> speakerFrames{};

  bool outside() const { return window == WindowPhase::Out || window == WindowPhase::Along || window == WindowPhase::In; }
};

}
