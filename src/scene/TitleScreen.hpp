#pragma once
#include "MenuInput.hpp"
#include "PalmRoad.hpp"
#include "Text.hpp"
#include <types/types.h>
#include <optional>

namespace oh {

struct TitleArt {
  Font menu;
  std::vector<SpriteDraw> logo;
  std::vector<SpriteDraw> palms;
};

enum class TitleChoice { NewGame, Continue, Options, Exit, Controls };

// objTitleUpdated: the logo over the palm road and the main menu.
class TitleScreen {
public:
  // Controls opens the options with that line.
  explicit TitleScreen(TitleChoice selected = TitleChoice::NewGame);

  enum class Menu { Main, Options, Volume };

  // Returns a choice that leaves the title. The options stay here and change the settings.
  std::optional<TitleChoice> step(const MenuInput& input, Settings& settings);
  Menu menu() const { return menu_; }
  usize line() const { return line_; }
  // The sound volume has changed enough to let the player hear it.
  bool testsSound() const { return testsSound_; }
  void append(std::vector<SpriteDraw>& draws, const TitleArt& art, const Settings& settings, glm::vec2 view, f32 amount) const;

private:
  void open(Menu menu, usize line);
  std::vector<std::string> labels(Menu menu, const Settings& settings) const;

  Menu menu_ = Menu::Main;
  usize line_ = 0;
  bool testsSound_ = false;
  // The player uses a touch screen.
  bool touch_ = false;
  DirectionPress press_;
  DirectionPress sidePress_;
  PalmRoad palms_{10};
  // The colors start at a random point of their cycle.
  f32 phase_;
  // The logo grows out of one flat layer.
  f32 reveal_ = 0;
  i32 steps_ = 0;
};

}
