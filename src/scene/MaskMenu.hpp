#pragma once
#include "Hud.hpp"
#include "Mask.hpp"
#include <types/types.h>
#include <array>
#include <bitset>
#include <optional>

namespace oh {

// The column of masks at the start of a mission. It slides in, waits for a choice and slides out.
class MaskMenu {
public:
  MaskMenu(UnlockedMasks unlocked, i32 selected);

  // Moves the selection when the vertical direction is pressed again, one mask at a time. A click on another mask in the
  // column chooses it, and one on the chosen mask confirms it. The click is from the center of the view.
  // A finger that drags moves the column with itself, and the drag is how far it has slid. The mask in the middle is the
  // chosen one and grows as it comes there. When the finger leaves, the column glides on as far as its speed carries it
  // and comes to rest on a mask. Beyond its ends it gives way a little and comes back.
  // Returns the chosen mask in the step that confirms it. Locked masks cannot be chosen.
  std::optional<i32> step(f32 vertical, bool confirm, std::optional<glm::vec2> click = {}, glm::vec2 view = {480, 270},
                          std::optional<glm::vec2> drag = {});
  bool finished() const { return finished_; }
  bool choosing() const { return choosing_; }
  i32 selected() const { return selected_; }
  std::string_view name() const;

  // The first mask relative to the middle of the view.
  f32 scroll() const { return scroll_; }
  // An amount below 1 draws the motion between the previous step and this one.
  void append(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, f32 amount = 1) const;

private:
  // Where a mask stands in the column.
  struct Slot {
    // Its middle below the top of the column.
    f32 middle = 0;
    // How much it is the mask in the middle, from 0 to 1. That one is larger, stands lower and takes more room.
    f32 weight = 0;
  };

  bool unlocked(i32 mask) const { return unlocked_.test(static_cast<usize>(mask)); }
  // The column with this mask in the middle. Between two masks both have a part of the weight, so a column that a finger
  // drags changes without a jump.
  static std::array<Slot, maskCount> slots(f32 focus);
  // The scroll that brings a mask to the middle, and the mask that this scroll brings nearest to it.
  static f32 scrollOf(i32 mask);
  static i32 maskAt(f32 scroll);
  // Moves the column with the finger, or brings it to rest on the chosen mask.
  void scrollColumn(std::optional<glm::vec2> drag);

  UnlockedMasks unlocked_;
  i32 selected_;
  bool choosing_ = true;
  bool finished_ = false;
  i32 direction_ = 0;
  i32 steps_ = 0;
  // How far the column is open, from 0 to 32.
  f32 slide_ = 0;
  // See scroll(). The drawing moves from the previous step to this one.
  f32 scroll_;
  f32 previousScroll_;
  // The mask in the middle, see slots(). The keys change it at once, as in GMX. Once a finger has dragged the column, it
  // follows the scroll.
  f32 focus_;
  f32 previousFocus_;
  bool follows_ = false;
  // The column has come up from below the view. Until then no finger drags it.
  bool arrived_ = false;
  // How far the finger had dragged in the last step, while one drags, and its speed in pixels a step.
  std::optional<f32> dragged_;
  f32 speed_ = 0;
  f32 exitSpeed_ = 8;
  f32 bars_ = 64;
};

}
