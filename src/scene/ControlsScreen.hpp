#pragma once
#include "MenuInput.hpp"
#include "PalmRoad.hpp"
#include "Settings.hpp"
#include "Text.hpp"
#include <types/types.h>
#include <optional>
#include <span>

namespace oh {

// The figure that shows each control, and the things around it.
struct ControlsArt {
  enum Pose : u8 { Walk, Punch, WithBat, SwingBat, Shoot, WithKnife, Execution, Call, PoseCount };
  enum Item : u8 { Bat, Knife, Enemy, Machine, ItemCount };

  Font menu;
  std::vector<SpriteDraw> palms;
  std::array<std::vector<SpriteDraw>, PoseCount> poses;
  std::array<SpriteDraw, ItemCount> items;
};

// objShowControls: one page for each control. Some of them can get other keys. A gamepad gets its buttons in the options.
class ControlsScreen {
public:
  // Returns true when the player goes back.
  bool step(const MenuInput& input, Settings& settings);
  usize page() const { return page_; }
  // The control that waits for its new key.
  std::optional<Control> editing() const;
  // What the page names for its control, with the keys or with the buttons of the gamepad that plays.
  std::string input(const Settings& settings) const;
  void append(std::vector<SpriteDraw>& draws, const ControlsArt& art, const Settings& settings, glm::vec2 view, f32 amount) const;

private:
  // Steps after a change in which the keys do not turn the page.
  static constexpr i32 calmSteps = 10;

  DirectionPress sideways_;
  PalmRoad palms_{10};
  usize page_ = 0;
  // The position in the list of controls of this page.
  std::optional<usize> edited_;
  std::optional<PadBrand> pad_;
  // Comes back when the player cancels.
  Settings before_;
  i32 calm_ = 0;
  i32 pageSteps_ = 0;
  i32 steps_ = 0;
};

}
