#pragma once
#include "Settings.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <optional>

namespace oh {

struct PlayerInput {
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
  // A touch screen has no pointer that aims all the time. Without a look, a blow, a shot or a throw goes to the nearest
  // enemy in sight.
  bool assist = false;
  // A gamepad plays, so the hints name its buttons.
  std::optional<PadBrand> pad;
  // A finger has tapped the picture here, from the center of the view. It locks the aim on whoever stands there, and a
  // second tap on him lets him go.
  std::optional<glm::vec2> tap;
  // A finger drags a page that follows it, such as the row of chapters: how far it has come since it began to slide.
  std::optional<glm::vec2> drag;

  // Space works like the mouse buttons wherever nobody fights.
  bool acts() const { return attackPressed || secondaryPressed || executePressed; }
};

}
