#pragma once
#include "app/TouchControls.hpp"
#include "scene/GameLoop.hpp"
#include "scene/PlayerInput.hpp"
#include "scene/Settings.hpp"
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
// at any angle, and the right one aims and turns the player. Where nobody fights, he turns to where he walks while the right
// stick rests. The five actions of a fight have the buttons of the settings:
// by default the right trigger attacks, the left one takes and throws, the south button finishes or takes a shield, the
// left shoulder looks further and a click of the right stick locks on. Start pauses. In the menus the stick or the pad
// chooses, the south button or Start confirms and the east button goes back; a pad of Nintendo has these two the other way. In the puzzle of the letters the left stick
// moves a crosshair and the button of the attack carries the letter under it, as in objPuzzle. Whoever touches the keys,
// the mouse or the screen takes over again.
class GamepadControls {
public:
  // Bind: a menu hears that a button or a trigger has gone down, see lastPressed.
  enum class Press : u8 { Attack, Secondary, SecondaryRelease, Finish, Lock, Back, Confirm, Restart, Bind };

  // The buttons of the five actions, as the settings have them.
  void bind(const std::array<PadInput, padActionCount>& buttons) { bindings_ = buttons; }
  // Whose gamepad plays: the menus and the names of the buttons depend on it.
  void setBrand(PadBrand brand) { brand_ = brand; }
  // The button or the trigger of the last Bind.
  PadInput lastPressed() const { return lastPressed_; }

  // A button goes down or up. Returns what it asks the game for.
  std::vector<Press> button(PadButton button, bool down, const TouchFacts& facts);
  // A stick or a trigger moves. Returns what a trigger asks the game for.
  std::vector<Press> axis(PadAxis axis, f32 value, const TouchFacts& facts);
  // What the game shows at the end of a frame. The aim stays where the right stick has left it, but not beyond the fight.
  void follow(const TouchFacts& facts);
  // The gamepad has been used last. Then its walk and aim take the place of those of the mouse and the screen.
  bool active() const { return active_; }
  void deactivate();
  // Walking, aiming and the triggers that are held. The player faces this way before the right stick has aimed. The lean is
  // that of RoomSession::cursorLean: a mouse points at a place in the picture, but a stick at a direction from the player.
  void apply(PlayerInput& input, const TouchFacts& facts, f32 facing, glm::vec2 lean = {0, 0}) const;

  // The same with SDL and the game: opens and closes the pads, and the game hears the presses. A room pauses when the gamepad
  // that plays is gone, such as one with an empty battery. Returns whether the event was one of a gamepad.
  bool takeEvent(const SDL_Event& event, GameLoop& loop);
  void apply(PlayerInput& input, const GameLoop& loop) const;

  // scrXboxPlayerLook turns the player only beyond a third of the right stick, and the crosshair goes up to this far.
  static constexpr f32 aimDead = 12'000.0F / 32'767;
  static constexpr f32 aimReach = 32'767 * 0.009F;
  // Less than that walks nowhere. The original takes about half of the stick for a step.
  static constexpr f32 walkDead = 0.25F;
  // A menu takes a stick that is half down as a press of the pad.
  static constexpr f32 menuDead = 0.5F;
  // objPuzzle moves its crosshair this far in a step, sideways beyond almost half of the stick and up or down beyond a
  // sixth of it. The crosshair stays in the picture of the original.
  static constexpr f32 puzzleSpeed = 3;
  static constexpr f32 puzzleSideDead = 15'000.0F / 32'767;
  static constexpr f32 puzzleUpDead = 5'000.0F / 32'767;
  static constexpr glm::vec2 puzzleReach{240, 135};
  // gettrigger_r and gettrigger_l of GMX go to 255.
  static constexpr f32 attackTrigger = 20.0F / 255;
  static constexpr f32 secondaryTrigger = 50.0F / 255;

private:
  // Remembers which gamepad has been used last.
  void use(u32 pad);
  bool held(PadButton button) const { return buttons_[static_cast<usize>(button)]; }
  bool held(PadInput input) const;
  bool acts(PadAction action) const { return held(bindings_[static_cast<usize>(action)]); }
  f32 value(PadAxis axis) const { return axes_[static_cast<usize>(axis)]; }
  glm::vec2 stick(PadAxis x) const;
  // The pad, or the stick taken as one.
  glm::vec2 steps() const;
  // What a button or a trigger that went down or up asks for.
  std::vector<Press> change(PadInput input, bool before, const TouchFacts& facts);

  bool active_ = false;
  // The gamepad that has been used last, by its number in SDL.
  u32 pad_ = 0;
  PadBrand brand_ = PadBrand::Xbox;
  std::array<bool, static_cast<usize>(PadButton::Count)> buttons_{};
  std::array<f32, static_cast<usize>(PadAxis::Count)> axes_{};
  // The right stick has aimed here last, from the middle of the view.
  std::optional<glm::vec2> aim_;
  std::array<PadInput, padActionCount> bindings_ = Settings{}.buttons;
  // The crosshair of the puzzle, from the middle of the view, and the step to which it has moved.
  glm::vec2 cursor_{0, 0};
  u64 cursorStep_ = 0;
  TouchStage stage_ = TouchStage::Menu;
  PadInput lastPressed_ = PadInput::Count;
};

}
