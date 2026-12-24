#pragma once
#include "Settings.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <cmath>
#include <optional>

namespace oh {

struct MenuInput {
  // Held direction keys.
  glm::vec2 direction{0, 0};
  bool confirm = false;
  bool back = false;
  // The key that was pressed in this step, for the page that changes the keys.
  std::optional<Key> key;
  // The button or the trigger of a gamepad that went down in this step, for the page that binds them.
  std::optional<PadInput> button;
  // The player uses a touch screen, so the options have a line for it.
  bool touch = false;
  // The player uses a gamepad, so the pages name its buttons.
  std::optional<PadBrand> pad;
  // A click or a tap at this place, in GMX pixels from the center of the view. A tap only acts on what it hits, while a
  // click also confirms.
  std::optional<glm::vec2> click;
  // A finger drags the page, such as the row of chapters: how far it has come since it began to slide, in GMX pixels.
  std::optional<glm::vec2> drag;
  // The size of the view, for the lines that a click can hit.
  glm::vec2 view{480, 270};
};

// The line of a menu that a click hits. The lines are rows of this height around their middles, which stand one below
// another, and they are narrower than the view.
inline std::optional<usize> lineAt(glm::vec2 click, glm::vec2 first, f32 spacing, usize count, f32 left, f32 right) {
  if (click.x < first.x + left || click.x > first.x + right) return std::nullopt;
  const auto row = std::floor((click.y - first.y) / spacing + 0.5F);
  if (row < 0 || row >= static_cast<f32>(count)) return std::nullopt;
  return static_cast<usize>(row);
}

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
