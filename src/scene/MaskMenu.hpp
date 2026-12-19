#pragma once

#include "Hud.hpp"
#include "Mask.hpp"

#include <types/types.h>

#include <bitset>
#include <optional>

namespace openhotline {

using UnlockedMasks = std::bitset<maskCount>;

// The column of masks at the start of a mission. It slides in, waits for a choice and slides out.
class MaskMenu {
public:
  MaskMenu(UnlockedMasks unlocked, i32 selected);

  // Moves the selection when the vertical direction is pressed again, one mask at a time.
  // Returns the chosen mask in the step that confirms it. Locked masks cannot be chosen.
  std::optional<i32> step(f32 vertical, bool confirm);
  bool finished() const { return finished_; }
  bool choosing() const { return choosing_; }
  i32 selected() const { return selected_; }
  std::string_view name() const;

  void append(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view) const;

private:
  bool unlocked(i32 mask) const { return unlocked_.test(static_cast<usize>(mask)); }

  UnlockedMasks unlocked_;
  i32 selected_;
  bool choosing_ = true;
  bool finished_ = false;
  i32 direction_ = 0;
  i32 steps_ = 0;
  // How far the column is open, from 0 to 32.
  f32 slide_ = 0;
  // The first mask relative to the middle of the view.
  f32 scroll_;
  f32 exitSpeed_ = 8;
  f32 bars_ = 64;
};

}
