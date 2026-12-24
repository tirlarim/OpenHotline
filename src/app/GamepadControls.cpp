#include "GamepadControls.hpp"
#include "scene/Angles.hpp"
#include "storage/Storage.hpp"
#include <SDL3/SDL.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <cmath>

namespace oh {
namespace {

constexpr i32 escapeCode = 41;
constexpr i32 returnCode = 40;

// Only a fight takes the triggers, the sticks and the shoulders.
bool fights(const TouchFacts& facts) { return facts.stage == TouchStage::Fight; }

// A stick that lies still trembles a little, so only this counts as use.
bool deliberate(f32 value) { return std::abs(value) > GamepadControls::walkDead; }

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

// The buttons that an action can have, as the settings name them.
std::optional<PadInput> bindable(PadButton button) {
  switch (button) {
    case PadButton::South: return PadInput::South;
    case PadButton::East: return PadInput::East;
    case PadButton::West: return PadInput::West;
    case PadButton::North: return PadInput::North;
    case PadButton::LeftShoulder: return PadInput::LeftShoulder;
    case PadButton::RightShoulder: return PadInput::RightShoulder;
    case PadButton::LeftStick: return PadInput::LeftStick;
    case PadButton::RightStick: return PadInput::RightStick;
    default: return std::nullopt;
  }
}

// By the label of the lower button, which SDL knows for every gamepad.
PadBrand brandOf(u32 pad) {
  switch (SDL_GetGamepadButtonLabel(SDL_GetGamepadFromID(pad), SDL_GAMEPAD_BUTTON_SOUTH)) {
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return PadBrand::PlayStation;
    case SDL_GAMEPAD_BUTTON_LABEL_B: return PadBrand::Nintendo;
    default: return PadBrand::Xbox;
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

bool GamepadControls::held(PadInput input) const {
  switch (input) {
    case PadInput::South: return held(PadButton::South);
    case PadInput::East: return held(PadButton::East);
    case PadInput::West: return held(PadButton::West);
    case PadInput::North: return held(PadButton::North);
    case PadInput::LeftShoulder: return held(PadButton::LeftShoulder);
    case PadInput::RightShoulder: return held(PadButton::RightShoulder);
    // gettrigger_r and gettrigger_l of GMX: the right one counts sooner, whatever it does.
    case PadInput::LeftTrigger: return value(PadAxis::LeftTrigger) > secondaryTrigger;
    case PadInput::RightTrigger: return value(PadAxis::RightTrigger) > attackTrigger;
    case PadInput::LeftStick: return held(PadButton::LeftStick);
    case PadInput::RightStick: return held(PadButton::RightStick);
    case PadInput::Count: break;
  }
  return false;
}

std::vector<GamepadControls::Press> GamepadControls::change(PadInput input, bool before, const TouchFacts& facts) {
  const bool now = held(input);
  if (now == before) return {};
  if (facts.stage == TouchStage::Menu) {
    if (!now) return {};
    lastPressed_ = input;
    return {Press::Bind};
  }
  // objPuzzle takes the letter under the crosshair as the trigger goes down, and lets it go as it comes up.
  if (facts.stage == TouchStage::Puzzle) {
    if (now && input == bindings_[static_cast<usize>(PadAction::Attack)]) return {Press::Attack};
    return {};
  }
  // The button of the attack goes on in talks and in the pictures between the rooms, like the left mouse button.
  if (facts.stage == TouchStage::Talk || facts.stage == TouchStage::Scene) {
    if (now && input == bindings_[static_cast<usize>(PadAction::Attack)]) return {Press::Confirm};
    return {};
  }
  if (!fights(facts)) return {};
  std::vector<Press> presses;
  for (usize index = 0; index < padActionCount; ++index) {
    if (bindings_[index] != input) continue;
    switch (static_cast<PadAction>(index)) {
      case PadAction::Attack: if (now) presses.push_back(Press::Attack); break;
      case PadAction::Take: presses.push_back(now ? Press::Secondary : Press::SecondaryRelease); break;
      // scrKillShield.
      case PadAction::Finish: if (now) presses.push_back(Press::Finish); break;
      case PadAction::Lock: if (now) presses.push_back(Press::Lock); break;
      // The look lasts while the button is held, see apply.
      case PadAction::Look:
      case PadAction::Count: break;
    }
  }
  return presses;
}

std::vector<GamepadControls::Press> GamepadControls::button(PadButton button, bool down, const TouchFacts& facts) {
  const auto input = bindable(button);
  const bool before = input && held(*input);
  buttons_[static_cast<usize>(button)] = down;
  if (down) active_ = true;
  auto presses = input ? change(*input, before, facts) : std::vector<Press>{};
  if (!down) return presses;
  // These buttons keep their meaning outside of a fight, and Start everywhere.
  const auto stage = facts.stage;
  const auto ask = [&](Press press) { presses.push_back(press); };
  const bool rightConfirms = padConfirm(brand_) == PadInput::East;
  const auto confirm = rightConfirms ? PadButton::East : PadButton::South;
  const auto back = rightConfirms ? PadButton::South : PadButton::East;
  if (input == padReplay && facts.replays) {
    ask(Press::Restart);
  } else if (button == confirm) {
    // Outside of a fight checkbutton counts A like Start.
    if (stage == TouchStage::Dead) ask(Press::Restart);
    else if (stage != TouchStage::Fight && stage != TouchStage::Puzzle) ask(Press::Confirm);
  } else if (button == back) {
    if (stage == TouchStage::Menu || stage == TouchStage::Pause || stage == TouchStage::Puzzle) ask(Press::Back);
  } else if (button == PadButton::Start) {
    if (stage == TouchStage::Dead) ask(Press::Restart);
    else if (stage == TouchStage::Menu || stage == TouchStage::Pause) ask(Press::Confirm);
    else ask(Press::Back);
  } else if (button == PadButton::Back) {
    // scrXboxPuzzleQuit.
    if (stage == TouchStage::Puzzle) ask(Press::Back);
  }
  return presses;
}

std::vector<GamepadControls::Press> GamepadControls::axis(PadAxis axis, f32 value, const TouchFacts& facts) {
  const auto trigger = axis == PadAxis::LeftTrigger ? std::optional(PadInput::LeftTrigger) :
                       axis == PadAxis::RightTrigger ? std::optional(PadInput::RightTrigger) : std::nullopt;
  const bool before = trigger && held(*trigger);
  axes_[static_cast<usize>(axis)] = value;
  if (deliberate(value)) active_ = true;
  return trigger ? change(*trigger, before, facts) : std::vector<Press>{};
}

void GamepadControls::follow(const TouchFacts& facts) {
  // GMX reads the stick once a step. A stick that springs back sends one axis after the other, and between them it may
  // point aside, so only where it rests at the end of a frame counts.
  if (!fights(facts) || facts.calm) aim_.reset();
  else if (const auto right = stick(PadAxis::RightX); glm::length(right) > aimDead) aim_ = right * aimReach;
  // The crosshair of the puzzle moves with the steps of the game, whatever the rate of the screen.
  if (facts.stage == TouchStage::Puzzle) {
    if (stage_ != TouchStage::Puzzle) cursor_ = {0, 0};
    else {
      const auto left = stick(PadAxis::LeftX);
      const glm::vec2 push{left.x > puzzleSideDead ? 1.0F : left.x < -puzzleSideDead ? -1.0F : 0.0F,
                           left.y > puzzleUpDead ? 1.0F : left.y < -puzzleUpDead ? -1.0F : 0.0F};
      cursor_ = glm::clamp(cursor_ + push * puzzleSpeed * static_cast<f32>(facts.step - cursorStep_), -puzzleReach, puzzleReach);
    }
    cursorStep_ = facts.step;
  }
  stage_ = facts.stage;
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

void GamepadControls::apply(PlayerInput& input, const TouchFacts& facts, f32 facing, glm::vec2 lean) const {
  if (!active_) return;
  // Nothing of the screen or the mouse stays behind the gamepad.
  input.assist = false;
  input.pad = brand_;
  input.look.reset();
  input.movement = steps();
  if (facts.stage == TouchStage::Puzzle) {
    input.movement = {0, 0};
    input.look = cursor_;
    input.attackHeld = acts(PadAction::Attack);
    return;
  }
  // As with the mouse: one button held skips a talk, and the other one lets the results count faster.
  if (facts.stage == TouchStage::Talk) input.secondaryHeld = acts(PadAction::Take);
  if (facts.stage == TouchStage::Scene) input.attackHeld = acts(PadAction::Attack);
  if (!fights(facts)) return;
  input.attackHeld = acts(PadAction::Attack);
  input.secondaryHeld = acts(PadAction::Take);
  // As Shift on the keys.
  input.lookFurther = acts(PadAction::Look);
  // The pad walks in eight directions, the stick at any angle and always at full speed.
  const auto left = stick(PadAxis::LeftX);
  if (input.movement == glm::vec2(0) && glm::length(left) > walkDead) input.movement = glm::normalize(left);
  const auto right = stick(PadAxis::RightX);
  if (glm::length(right) > aimDead) input.look = right * aimReach - lean;
  // scrXboxPlayerLook turns objPlayerMouseHouse to where he walks. Without a look the room does the same.
  else if (facts.calm) return;
  // Before the right stick has aimed, the crosshair lies where the player looks, as near as the stick begins to turn him.
  else input.look = aim_.value_or(directionVector(facing) * (aimDead * aimReach)) - lean;
}

void GamepadControls::use(u32 pad) {
  if (pad == pad_) return;
  pad_ = pad;
  setBrand(brandOf(pad));
}

bool GamepadControls::takeEvent(const SDL_Event& event, GameLoop& loop) {
  switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED: SDL_OpenGamepad(event.gdevice.which); return true;
    case SDL_EVENT_GAMEPAD_REMOVED: {
      if (auto* pad = SDL_GetGamepadFromID(event.gdevice.which)) SDL_CloseGamepad(pad);
      if (event.gdevice.which != pad_) return true;
      buttons_ = {};
      axes_ = {};
      const auto stage = touchFacts(loop).stage;
      if (active_ && (stage == TouchStage::Fight || stage == TouchStage::Talk)) loop.press(keyFor(escapeCode));
      return true;
    }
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
  bind(loop.settings().buttons);
  if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
    const auto pressed = padButton(event.gbutton.button);
    if (!pressed) return true;
    use(event.gbutton.which);
    presses = button(*pressed, event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN, facts);
  } else if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
    const auto moved = padAxis(event.gaxis.axis);
    if (!moved) return true;
    const auto value = std::clamp(static_cast<f32>(event.gaxis.value) / 32'767, -1.0F, 1.0F);
    if (deliberate(value)) use(event.gaxis.which);
    presses = axis(*moved, value, facts);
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
      case Press::Bind: loop.press(lastPressed_); break;
    }
  }
  return true;
}

void GamepadControls::apply(PlayerInput& input, const GameLoop& loop) const {
  if (!active_) return;
  const auto facts = touchFacts(loop);
  const auto& player = loop.run().player();
  if (fights(facts)) apply(input, facts, player.facing(), player.cursorLean());
  else apply(input, facts, 0);
}

}
