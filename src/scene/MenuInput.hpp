#pragma once
#include "Settings.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <optional>

namespace oh {

struct MenuInput {
  // Held direction keys.
  glm::vec2 direction{0, 0};
  bool confirm = false;
  bool back = false;
  // The key that was pressed in this step, for the page that changes the keys.
  std::optional<Key> key;
  // The player uses a touch screen, so the options have a line for it.
  bool touch = false;
};

// Turns a held direction into single presses. A key that is down at the start does not count.
class DirectionPress {
public:
  i32 step(f32 direction) {
    const auto now = direction > 0 ? 1 : direction < 0 ? -1 : 0;
    const auto pressed = now != 0 && known_ && now != last_ ? now : 0;
    last_ = now;
    known_ = true;
    return pressed;
  }

private:
  i32 last_ = 0;
  bool known_ = false;
};

}
