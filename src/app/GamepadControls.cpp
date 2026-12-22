#include "GamepadControls.hpp"
#include "scene/Angles.hpp"
#include "storage/Storage.hpp"
#include <SDL3/SDL.h>
#include <glm/geometric.hpp>
#include <cmath>

namespace oh {
namespace {

constexpr i32 escapeCode = 41;
constexpr i32 returnCode = 40;

// Only a fight takes the triggers, the sticks and the shoulders.
bool fights(const TouchFacts& facts) { return facts.stage == TouchStage::Fight; }

std::optional<PadButton> padButton(Uint8 button) {
  switch (static_cast<SDL_GamepadButton>(button)) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return PadButton::South;
    case SDL_GAMEPAD_BUTTON_EAST: return PadButton::East;
    case SDL_GAMEPAD_BUTTON_WEST: return PadButton::West;
    case SDL_GAMEPAD_BUTTON_NORTH: return PadButton::North;
    case SDL_GAMEPAD_BUTTON_BACK: return PadButton::Back;
    case SDL_GAMEPAD_BUTTON_START: return PadButton::Start;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return PadButton::LeftStick;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return PadButton::RightStick;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return PadButton::LeftShoulder;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return PadButton::RightShoulder;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return PadButton::Up;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return PadButton::Down;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return PadButton::Left;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return PadButton::Right;
    default: return std::nullopt;
  }
}

std::optional<PadAxis> padAxis(Uint8 axis) {
  switch (static_cast<SDL_GamepadAxis>(axis)) {
    case SDL_GAMEPAD_AXIS_LEFTX: return PadAxis::LeftX;
    case SDL_GAMEPAD_AXIS_LEFTY: return PadAxis::LeftY;
    case SDL_GAMEPAD_AXIS_RIGHTX: return PadAxis::RightX;
    case SDL_GAMEPAD_AXIS_RIGHTY: return PadAxis::RightY;
    case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return PadAxis::LeftTrigger;
    case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return PadAxis::RightTrigger;
    default: return std::nullopt;
  }
}

}

std::vector<GamepadControls::Press> GamepadControls::button(PadButton button, bool down, const TouchFacts& facts) {
  const bool before = secondaryHeld();
  buttons_[static_cast<usize>(button)] = down;
  if (down) active_ = true;
  if (button == PadButton::RightShoulder) return fights(facts) ? secondaryChange(before) : std::vector<Press>{};
  if (!down) return {};
  const auto stage = facts.stage;
  switch (button) {
    case PadButton::South:
      // scrKillShield in a fight. Everywhere else checkbutton counts A like Start.
      if (stage == TouchStage::Fight) return {Press::Finish};
      if (stage == TouchStage::Dead) return {Press::Restart};
      if (stage == TouchStage::Puzzle) return {};
      return {Press::Confirm};
    case PadButton::Start:
      if (stage == TouchStage::Dead) return {Press::Restart};
      if (stage == TouchStage::Menu || stage == TouchStage::Pause) return {Press::Confirm};
      return {Press::Back};
    case PadButton::East:
      if (stage == TouchStage::Menu || stage == TouchStage::Pause || stage == TouchStage::Puzzle) return {Press::Back};
      return {};
    case PadButton::RightStick:
      if (stage == TouchStage::Fight) return {Press::Lock};
      return {};
    default: return {};
  }
}

std::vector<GamepadControls::Press> GamepadControls::axis(PadAxis axis, f32 value, const TouchFacts& facts) {
  const bool secondary = secondaryHeld();
  const bool attack = this->value(PadAxis::RightTrigger) > attackTrigger;
  axes_[static_cast<usize>(axis)] = value;
  // A stick that lies still trembles a little, so only a deliberate push counts as use.
  if (std::abs(value) > walkDead) active_ = true;
  if (!fights(facts)) return {};
  if (axis == PadAxis::LeftTrigger) return secondaryChange(secondary);
  if (axis == PadAxis::RightTrigger && !attack && value > attackTrigger) return {Press::Attack};
  return {};
}

std::vector<GamepadControls::Press> GamepadControls::secondaryChange(bool before) {
  const bool now = secondaryHeld();
  if (now == before) return {};
  return {now ? Press::Secondary : Press::SecondaryRelease};
}

void GamepadControls::follow(const TouchFacts& facts) {
  // GMX reads the stick once a step. A stick that springs back sends one axis after the other, and between them it may
  // point aside, so only where it rests at the end of a frame counts.
  if (!fights(facts)) aim_.reset();
  else if (const auto right = stick(PadAxis::RightX); glm::length(right) > aimDead) aim_ = right * aimReach;
}

void GamepadControls::deactivate() {
  active_ = false;
  aim_.reset();
}

glm::vec2 GamepadControls::stick(PadAxis x) const {
  const auto index = static_cast<usize>(x);
  return {axes_[index], axes_[index + 1]};
}

glm::vec2 GamepadControls::steps() const {
  const glm::vec2 pad{static_cast<f32>(held(PadButton::Right)) - static_cast<f32>(held(PadButton::Left)),
                      static_cast<f32>(held(PadButton::Down)) - static_cast<f32>(held(PadButton::Up))};
  if (pad != glm::vec2(0)) return pad;
  const auto left = stick(PadAxis::LeftX);
  const auto step = [](f32 value) { return value > menuDead ? 1.0F : value < -menuDead ? -1.0F : 0.0F; };
  return {step(left.x), step(left.y)};
}

void GamepadControls::apply(PlayerInput& input, const TouchFacts& facts, f32 facing) const {
  if (!active_) return;
  // Nothing of the screen or the mouse stays behind the gamepad.
  input.assist = false;
  input.pad = true;
  input.look.reset();
  input.movement = steps();
  if (!fights(facts)) return;
  input.attackHeld = value(PadAxis::RightTrigger) > attackTrigger;
  input.secondaryHeld = secondaryHeld();
  // The left shoulder does what Shift does on the keys.
  input.lookFurther = held(PadButton::LeftShoulder);
  // The pad walks in eight directions, the stick at any angle and always at full speed.
  const auto left = stick(PadAxis::LeftX);
  if (input.movement == glm::vec2(0) && glm::length(left) > walkDead) input.movement = glm::normalize(left);
  // Before the right stick has aimed, the crosshair lies where the player looks, as near as the stick begins to turn him.
  const auto right = stick(PadAxis::RightX);
  input.look = glm::length(right) > aimDead ? right * aimReach : aim_ ? *aim_ : directionVector(facing) * (aimDead * aimReach);
}

bool GamepadControls::takeEvent(const SDL_Event& event, GameLoop& loop) {
  switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED: SDL_OpenGamepad(event.gdevice.which); return true;
    case SDL_EVENT_GAMEPAD_REMOVED:
      if (auto* pad = SDL_GetGamepadFromID(event.gdevice.which)) SDL_CloseGamepad(pad);
      buttons_ = {};
      axes_ = {};
      return true;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_FINGER_DOWN:
      deactivate();
      return false;
    default: break;
  }
  std::vector<Press> presses;
  const auto facts = touchFacts(loop);
  if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
    const auto pressed = padButton(event.gbutton.button);
    if (!pressed) return true;
    presses = button(*pressed, event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN, facts);
  } else if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
    const auto moved = padAxis(event.gaxis.axis);
    if (!moved) return true;
    presses = axis(*moved, std::clamp(static_cast<f32>(event.gaxis.value) / 32'767, -1.0F, 1.0F), facts);
  } else {
    return false;
  }
  for (const auto press : presses) {
    switch (press) {
      case Press::Attack: loop.press(GameLoop::Button::Left); break;
      case Press::Secondary: loop.press(GameLoop::Button::Right); break;
      case Press::SecondaryRelease: loop.release(GameLoop::Button::Right); break;
      case Press::Finish: loop.press(loop.settings().key(Control::Execute)); break;
      case Press::Lock: loop.press(GameLoop::Button::Middle); break;
      case Press::Back: loop.press(keyFor(escapeCode)); break;
      case Press::Confirm: loop.press(keyFor(returnCode)); break;
      case Press::Restart: loop.press(loop.settings().key(Control::Restart)); break;
    }
  }
  return true;
}

void GamepadControls::apply(PlayerInput& input, const GameLoop& loop) const {
  if (!active_) return;
  const auto facts = touchFacts(loop);
  apply(input, facts, facts.stage == TouchStage::Fight ? loop.run().player().facing() : 0);
}

}
