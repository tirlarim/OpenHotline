#pragma once

#include "Collision.hpp"
#include "Conversation.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <optional>
#include <vector>

namespace openhotline {

// A window of the hotel suite. The player climbs out, walks along the wall and steps onto the balcony.
struct Ledge {
  // The player opens the window when he touches this.
  CollisionBox touch;
  SpriteDraw window;
  std::optional<glm::vec2> shadow;
  SpriteDraw sill;
  // The open casement.
  std::vector<SpriteDraw> casement;
  SpriteDraw arrow;
  // Where he stands outside.
  glm::vec2 start;
  std::vector<SpriteDraw> climbOut;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> climbOver;
};

// The janitors look at the player and say nothing.
struct Janitor {
  glm::vec2 position;
  Face face;
};

// The case with the fire axe opens at a touch.
struct AxeCase {
  std::vector<SpriteDraw> frames;
  CollisionBox touch;
  glm::vec2 drop;
};

struct HotelState {
  // Steps since the player has opened the window. He can do it once.
  std::optional<i32> windowSteps;
  bool axeTaken = false;
  bool janitorMet = false;
};

}
