#pragma once
#include "Player.hpp"
#include "PlayerInput.hpp"
#include <types/types.h>
#include <glm/mat2x2.hpp>
#include <glm/vec2.hpp>
#include <optional>

namespace oh {

struct Room;
struct RoomState;

struct FollowCamera {
  glm::vec2 center;
  f32 angle = 0;

  // From the room to the view. As in GameMaker, the picture turns counterclockwise for a positive angle.
  glm::mat2 rotation() const;
  // Where a place in the room is in the view, with the origin in its top-left corner.
  glm::vec2 toView(glm::vec2 position, glm::vec2 viewSize) const;
  // Tilts the picture more the further it is from the middle of the room.
  void tilt(glm::vec2 offset);
};

// What the player sees of the room, and where he aims.
struct PlayerView {
  FollowCamera camera;
  // Holding Shift moves the crosshair further away.
  f32 cursorReach = 1;
  // How far the view rests from the player, if it stays near the middle of the room instead of looking ahead.
  glm::vec2 cursorLean{0, 0};
  // The view has left the player for a speaker, a train or somebody else.
  bool away = false;
  // The place of the crosshair in the room after the last step. It stays there when the player dies.
  std::optional<glm::vec2> crosshair;
  // Whom an attack without a pointer goes to, by his index as for a lock.
  std::optional<usize> assist;
};

glm::vec2 roomCenter(const Room& room);

// How far the crosshair goes, and how far the view leaves it behind. Both ease like the camera.
void reachFurther(PlayerView& view, f32 reach);
void leanCursor(PlayerView& view, glm::vec2 lean);
// The vector from the player to the crosshair. The mouse position is relative to the center of the view.
glm::vec2 cursorOffset(const PlayerView& view, glm::vec2 look);
// Where an enemy is, by his index. The targets of the scenes follow after the last enemy.
std::optional<glm::vec2> targetPlace(const RoomState& state, usize index);
std::optional<glm::vec2> lockedPlace(const Player& player, const RoomState& state);
// Whom an attack goes to while no pointer aims: the nearest enemy in sight, and rather one that the player faces already.
std::optional<usize> assistTarget(const Player& player, const PlayerView& view, const Room& room, const RoomState& state);
// The vector from the player to whatever he aims at, if there is a target or a cursor.
std::optional<glm::vec2> aimOffset(const Player& player, const PlayerView& view, const RoomState& state, std::optional<glm::vec2> look);
// Locks the aim on somebody, or releases it.
void stepLock(Player& player, const PlayerView& view, const Room& room, RoomState& state, const PlayerInput& input);
void turnTo(Player& player, glm::vec2 aim);

// One step of the camera. It goes to a place that has nothing to do with the player,
void follow(PlayerView& view, const Room& room, glm::vec2 place, f32 ease);
// to somebody beside the panel with his words,
void frameSubject(PlayerView& view, const Room& room, glm::vec2 subject);
// rests between the player and the middle of the room, at once or with easing,
void holdAt(PlayerView& view, const Room& room, glm::vec2 place);
void restAt(PlayerView& view, const Room& room, glm::vec2 place);
// or looks ahead of him.
void lookAhead(PlayerView& view, const Room& room, glm::vec2 place, glm::vec2 ahead);

}
