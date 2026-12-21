#pragma once
#include "scene/GameLoop.hpp"
#include "scene/PlayerInput.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#import <UIKit/UIKit.h>
#include <SDL3/SDL_events.h>
#include <array>
#include <optional>

namespace oh {

// The controls of the touch screen, drawn by Core Animation over the picture of the game.
// A finger that lands in the lower left part of the screen walks, like a stick that appears under it. A finger anywhere
// else aims there and attacks, like the mouse. The round buttons stand for the other keys and buttons of the mouse.
// In the menus the stick chooses, a tap confirms, and the button at the top left goes back.
class TouchControls {
public:
  // The controls draw into a view of their own over this one, which never takes a touch.
  explicit TouchControls(UIView* parent);
  ~TouchControls();
  TouchControls(const TouchControls&) = delete;
  TouchControls& operator=(const TouchControls&) = delete;

  // Takes the events of the fingers, in points of the window, and gives the presses to the loop.
  bool takeEvent(const SDL_Event& event, GameLoop& loop);
  // The player last touched the screen, rather than a mouse or the keys.
  bool active() const { return active_; }
  // A mouse or a key takes over until the next touch.
  void deactivate() { active_ = false; }
  // Walking, aiming and the held buttons, in a view of this size.
  void apply(PlayerInput& input, glm::vec2 view) const;
  // Shows the controls that the game needs now.
  void update(GameLoop::Mode mode);

private:
  enum class Button : u8 { Back, Restart, Grab, Execute, Lock, Look, Count };
  static constexpr usize buttonCount = static_cast<usize>(Button::Count);

  struct Finger {
    SDL_FingerID id = 0;
    bool down = false;
  };

  struct Stick : Finger {
    glm::vec2 origin{0, 0};
    glm::vec2 place{0, 0};
  };

  struct Place {
    glm::vec2 center;
    f32 radius;
  };

  glm::vec2 size() const;
  void layout();
  Place place(Button button) const;
  bool visible(Button button) const;
  std::optional<Button> buttonAt(glm::vec2 point) const;
  bool inStickArea(glm::vec2 point) const;
  void press(Button button, GameLoop& loop);
  void release(Button button, GameLoop& loop);
  void redraw();

  UIView* overlay_;
  std::array<CAShapeLayer*, buttonCount> buttonLayers_;
  CAShapeLayer* stickBase_;
  CAShapeLayer* stickKnob_;
  GameLoop::Mode mode_ = GameLoop::Mode::Menu;
  glm::vec2 laidOut_{0, 0};
  // An iPad usually has nothing but the touch screen, so the controls are there from the start.
  bool active_ = true;

  Stick stick_;
  Finger pointer_;
  std::array<Finger, buttonCount> buttons_{};
  // Where the player aims, as a share of the window. It stays after the finger goes up, like the cursor of a mouse.
  glm::vec2 aim_{0.65F, 0.5F};
};

}
