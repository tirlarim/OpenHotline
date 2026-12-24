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
  // Controls opens the options with that line. A program that may not end itself has no line for it, see FrontEnd.
  explicit TitleScreen(TitleChoice selected = TitleChoice::NewGame, bool quits = true);

  enum class Menu { Main, Options, Volume, Gamepad };

  // Returns a choice that leaves the title. The options stay here and change the settings.
  std::optional<TitleChoice> step(const MenuInput& input, Settings& settings);
  Menu menu() const { return menu_; }
  usize line() const { return line_; }
  // The action of the gamepad that waits for its new button.
  std::optional<PadAction> binding() const { return binding_; }
  // The lines of the page that is open, as they are drawn.
  std::vector<std::string> lines(const Settings& settings) const { return labels(menu_, settings); }
  // The sound volume has changed enough to let the player hear it.
  bool testsSound() const { return testsSound_; }
  void append(std::vector<SpriteDraw>& draws, const TitleArt& art, const Settings& settings, glm::vec2 view, f32 amount) const;

private:
  static constexpr f32 lineSpacing = 20;

  // The middle of the first line of the menu.
  static glm::vec2 firstLine(glm::vec2 view);
  // The line under a click from the center of the view.
  std::optional<usize> clickedLine(glm::vec2 click, glm::vec2 view, usize count) const;
  // The colors and the tilt of the whole picture follow this angle.
  f32 colorPhase(f32 amount) const;
  f32 tilt(f32 amount) const;
  void open(Menu menu, usize line);
  std::vector<std::string> labels(Menu menu, const Settings& settings) const;

  Menu menu_ = Menu::Main;
  usize line_ = 0;
  bool testsSound_ = false;
  // The player uses a touch screen.
  bool touch_ = false;
  std::optional<PadAction> binding_;
  // The gamepad that has been used last here.
  PadBrand pad_ = PadBrand::Xbox;
  // The main page has the line that leaves the game.
  bool quits_;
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
