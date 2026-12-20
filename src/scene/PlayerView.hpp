#pragma once

#include <types/types.h>

#include <glm/mat2x2.hpp>
#include <glm/vec2.hpp>

#include <optional>

namespace oh {

struct FollowCamera {
  glm::vec2 center;
  f32 angle = 0;

  // From the room to the view. As in GameMaker, the picture turns counterclockwise for a positive angle.
  glm::mat2 rotation() const;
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
};

}
