#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>

namespace oh {

struct WalkInput {
  glm::vec2 movement{0, 0};
  std::optional<glm::vec2> look;
  bool lookFurther = false;
  bool attackHeld = false;
  bool attackPressed = false;
  bool secondaryPressed = false;
  bool secondaryHeld = false;
  bool secondaryReleased = false;
  bool executePressed = false;
  // Locks the aim on the enemy under the cursor, or releases it.
  bool lockPressed = false;
  // The size of the view, for the lines in it that the mouse can choose.
  glm::vec2 view{480, 270};

  // Space works like the mouse buttons wherever nobody fights.
  bool acts() const { return attackPressed || secondaryPressed || executePressed; }
};

}
