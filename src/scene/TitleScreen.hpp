#pragma once

#include "MenuInput.hpp"
#include "PalmRoad.hpp"
#include "Text.hpp"

#include <types/types.h>

#include <optional>

namespace openhotline {

struct TitleArt {
  Font menu;
  std::vector<SpriteDraw> logo;
  std::vector<SpriteDraw> palms;
};

enum class TitleChoice { NewGame, Continue, Exit };

// objTitleUpdated: the logo over the palm road and the main menu.
class TitleScreen {
public:
  explicit TitleScreen(TitleChoice selected = TitleChoice::NewGame);

  std::optional<TitleChoice> step(const MenuInput& input);
  TitleChoice selected() const { return selected_; }
  void append(std::vector<SpriteDraw>& draws, const TitleArt& art, glm::vec2 view, f32 amount) const;

private:
  TitleChoice selected_;
  DirectionPress press_;
  PalmRoad palms_{10};
  // The colors start at a random point of their cycle.
  f32 phase_;
  // The logo grows out of one flat layer.
  f32 reveal_ = 0;
  i32 steps_ = 0;
};

}
