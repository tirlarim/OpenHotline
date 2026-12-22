#pragma once
#include "app/TouchControls.hpp"
#include "scene/GameLoop.hpp"
#include "scene/PlayerInput.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <array>
#include <optional>
#include <vector>

union SDL_Event;

namespace oh {

// The buttons of a gamepad by their place, as SDL names them: South is A on an Xbox pad and the cross on a PlayStation pad.
enum class PadButton : u8 { South, East, West, North, Back, Start, LeftStick, RightStick, LeftShoulder, RightShoulder, Up, Down, Left, Right, Count };
// Sticks go from -1 to 1, with y down, and triggers from 0 to 1.
enum class PadAxis : u8 { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger, Count };

// The controls of a gamepad, after scrXboxPlayerMouse, scrXboxPlayerLook and scrXboxPlayerMove of GMX. The left stick walks,
// at any angle, and the right one aims and turns the player. The right trigger attacks, the left trigger and the right
// shoulder take and throw, the south button finishes or takes a shield, a click of the right stick locks on, and Start
// pauses. In the menus the stick or the pad chooses, the south button or Start confirms and the east button goes back.
// Whoever touches the keys, the mouse or the screen takes over again.
class GamepadControls {
public:
  enum class Press : u8 { Attack, Secondary, SecondaryRelease, Finish, Lock, Back, Confirm, Restart };

  // A button goes down or up. Returns what it asks the game for.
  std::vector<Press> button(PadButton button, bool down, const TouchFacts& facts);
  // A stick or a trigger moves. Returns what a trigger asks the game for.
  std::vector<Press> axis(PadAxis axis, f32 value, const TouchFacts& facts);
  // What the game shows at the end of a frame. The aim stays where the right stick has left it, but not beyond the fight.
  void follow(const TouchFacts& facts);
  // The gamepad has been used last. Then its walk and aim take the place of those of the mouse and the screen.
  bool active() const { return active_; }
  void deactivate();
  // Walking, aiming and the triggers that are held. The player faces this way before the right stick has aimed.
  void apply(PlayerInput& input, const TouchFacts& facts, f32 facing) const;

  // The same with SDL and the game: opens and closes the pads, and the game hears the presses. Returns whether the event
  // was one of a gamepad.
  bool takeEvent(const SDL_Event& event, GameLoop& loop);
  void apply(PlayerInput& input, const GameLoop& loop) const;

  // scrXboxPlayerLook turns the player only beyond a third of the right stick, and the crosshair goes up to this far.
  static constexpr f32 aimDead = 12'000.0F / 32'767;
  static constexpr f32 aimReach = 32'767 * 0.009F;
  // Less than that walks nowhere. The original takes about half of the stick for a step.
  static constexpr f32 walkDead = 0.25F;
  // A menu takes a stick that is half down as a press of the pad.
  static constexpr f32 menuDead = 0.5F;
  // gettrigger_r and gettrigger_l of GMX go to 255.
  static constexpr f32 attackTrigger = 20.0F / 255;
  static constexpr f32 secondaryTrigger = 50.0F / 255;

private:
  bool held(PadButton button) const { return buttons_[static_cast<usize>(button)]; }
  f32 value(PadAxis axis) const { return axes_[static_cast<usize>(axis)]; }
  glm::vec2 stick(PadAxis x) const;
  // The pad, or the stick taken as one.
  glm::vec2 steps() const;
  // The left trigger or the right shoulder holds the weapon to take or to throw.
  bool secondaryHeld() const { return held(PadButton::RightShoulder) || value(PadAxis::LeftTrigger) > secondaryTrigger; }
  std::vector<Press> secondaryChange(bool before);

  bool active_ = false;
  std::array<bool, static_cast<usize>(PadButton::Count)> buttons_{};
  std::array<f32, static_cast<usize>(PadAxis::Count)> axes_{};
  // The right stick has aimed here last, from the middle of the view.
  std::optional<glm::vec2> aim_;
};

}
