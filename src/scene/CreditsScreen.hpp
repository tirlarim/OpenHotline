#pragma once
#include "MenuInput.hpp"
#include "Text.hpp"
#include <types/types.h>
#include <array>
#include <random>
#include <string>
#include <vector>

namespace oh {

struct CreditsArt {
  Font heading;
  Font names;
  std::vector<SpriteDraw> wave;
  // From resources/credits.json.
  std::vector<std::string> bands;
};

// objBandCredits: the names of the musicians over a red sea, on the way out of the game.
class CreditsScreen {
public:
  explicit CreditsScreen(std::vector<std::string> bands);

  // Returns true when the bars have closed or the player does not want to wait.
  bool step(const MenuInput& input);
  usize name() const { return name_; }
  void append(std::vector<SpriteDraw>& draws, const CreditsArt& art, glm::vec2 view, f32 amount) const;

private:
  struct Wave {
    f32 y;
    std::array<f32, 6> frames;
  };

  std::vector<std::string> names_;
  std::array<Wave, 4> waves_;
  usize name_ = 0;
  // Counts up to 80 for each name, after a short wait.
  i32 tick_ = -30;
  f32 spread_ = 300;
  f32 bars_ = 30;
  i32 steps_ = 0;
  // The light flickers in every step.
  std::array<f32, 2> flicker_{};
  std::mt19937 random_{std::random_device{}()};
};

}
