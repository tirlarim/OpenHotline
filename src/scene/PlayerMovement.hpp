#pragma once
#include "Mission.hpp"
#include "Player.hpp"
#include "Room.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>

namespace oh {

// What stands in the way of the player. The ways out of the room open and close with its state, so every question looks at
// the state again.
struct Ground {
  const Room& room;
  const RoomState& state;
  // Somebody talks to him, or has just stopped.
  bool talks = false;
};

// Everything that the rules of the player need besides him.
struct PlayerWorld {
  const Room& room;
  RoomState& state;
  MissionScore& score;
  Hud& hud;
  bool talks = false;

  Ground ground() const { return {room, state, talks}; }
};

// He can stand here and did not have to pass a closed exit.
bool placeFree(const Player& player, const Ground& ground, glm::vec2 position);
// One step along one axis with his velocity. He slips around the corner of a wall or of a doorway, but not against the
// direction that he pushes.
void moveAxis(Player& player, const Ground& ground, bool horizontal, f32 walkSpeed, glm::vec2 direction);
// One step on his feet. The direction is not longer than one.
void walk(Player& player, const Ground& ground, glm::vec2 direction, f32 speed);
// Every door that he touches swings away from him, also while he finishes somebody.
void pushDoors(const Player& player, const Room& room, RoomState& state);
// Nobody leaves the house any more when he is in it.
void watchExits(const Player& player, const Room& room, RoomState& state);
// The body of the dead player comes to rest.
void slideBody(Player& player, const PlayerWorld& world);
// Nothing but furniture and glass is between him and somebody at this place.
bool noticedFrom(const Player& player, const Ground& ground, glm::vec2 watcher, CollisionBox mask, f32 reach);
// objPlayerMouseHouse reaches twelve pixels ahead with either mouse button.
CollisionShape reach(const Player& player, const Room& room);
// The closest place where he can stand and that he can walk to.
std::optional<glm::vec2> standNear(const Player& player, const Ground& ground, glm::vec2 place, f32 reach);
// A scene begins, and he stands there with empty hands.
void letGoForScene(Player& player, RoomState& state);
// He can act again, but not with the click that ended the scene. If he cannot stand where he is, he goes to the closest place,
// and back to the other one if there is none.
void returnFromScene(Player& player, const Ground& ground, i32 reload = 20, std::optional<glm::vec2> otherwise = {});

}
