#include "HeldKeys.hpp"
#include "storage/Storage.hpp"
#include <SDL3/SDL_keyboard.h>
#include <algorithm>

namespace oh {

void readHeldKeys(PlayerInput& input, const Settings& settings) {
  const auto keys = SDL_GetKeyboardState(nullptr);
  const auto held = [&](Control control) { return keys[settings.key(control).code]; };
  // The arrow keys always walk, unless the player gave one of them another task.
  const auto walks = [&](Control control, i32 arrow) {
    return held(control) || (keys[arrow] && !std::ranges::contains(settings.keys, arrow, &Key::code));
  };
  const bool left = walks(Control::Left, SDL_SCANCODE_LEFT);
  const bool right = walks(Control::Right, SDL_SCANCODE_RIGHT);
  const bool up = walks(Control::Up, SDL_SCANCODE_UP);
  const bool down = walks(Control::Down, SDL_SCANCODE_DOWN);
  input.movement = {static_cast<f32>(right - left), static_cast<f32>(down - up)};
  input.lookFurther = held(Control::Look) || (isShift(settings.key(Control::Look).code) && (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]));
}

}
