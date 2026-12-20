#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <optional>
#include <vector>

namespace oh {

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

// A room where nobody counts points, because the player only follows somebody's words.
struct StoryState {
  // One for each light of the room.
  std::vector<LightState> lights;
  bool over = false;
};

// How the player lies on the floor when his story goes on somewhere else. He finds himself there in his dream.
struct Fallen {
  glm::vec2 position{264, 256};
  f32 angle = 0;
  f32 side = 1;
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

struct WalkRoom;
struct WalkRoomState;

// Sets the brightness that the lights of this color change to.
void aimLight(const WalkRoom& room, WalkRoomState& state, glm::vec3 color, f32 target);
// The camera prefers this one to the person who speaks.
std::optional<glm::vec2> brightLight(const WalkRoom& room, const WalkRoomState& state);

}
