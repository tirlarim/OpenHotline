#pragma once

#include "Text.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>

namespace openhotline {

struct PauseArt {
  Font title;
  Font menu;
};

PauseArt loadPauseArt(const std::filesystem::path& directory);

enum class PauseChoice { Resume, Restart, Quit };

// How to show the frozen picture behind the menu: two copies on top of each other that circle around the center.
struct PausePicture {
  // The first copy moves by this many GMX pixels and the second one by the opposite.
  glm::vec2 offset{0, 0};
  glm::vec3 tint{1, 1, 1};
  f32 firstAlpha = 1;
  f32 secondAlpha = 1;
};

// The menu over the frozen game. It slides in, and slides out again before the game goes on.
class PauseMenu {
public:
  // Moves the selection when the vertical direction is pressed again. Going back resumes the game.
  // Returns the choice in the step that carries it out, after its animation.
  std::optional<PauseChoice> step(f32 vertical, bool confirm, bool back);

  PauseChoice selected() const { return selected_; }
  PausePicture picture() const;
  // The share of the music volume.
  f32 volume() const;
  // The menu on a transparent background.
  GmxScene scene(const PauseArt& art, glm::vec2 view) const;

private:
  enum class Phase { Open, Closing, Quitting };

  // How far the letters and the choices have moved in.
  f32 progress() const;

  Phase phase_ = Phase::Open;
  PauseChoice selected_ = PauseChoice::Resume;
  // Empty until the first step, so a key held since the game does not move the selection.
  std::optional<i32> direction_;
  i32 steps_ = 0;
  i32 quitSteps_ = 0;
  f32 blur_ = 0;
  f32 bars_ = 0;
  f32 slide_ = 0;
};

}
