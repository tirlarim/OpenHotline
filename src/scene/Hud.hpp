#pragma once
#include "Settings.hpp"
#include "Text.hpp"
#include <types/types.h>
#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oh {

struct HudArt {
  Font points;
  Font banner;
  Font score;
  Font scoreRising;
  Font title;
  Font menu;
  Font description;
  std::vector<SpriteDraw> cursor;
  std::vector<SpriteDraw> actions;
  // Large masks for the menu.
  std::vector<SpriteDraw> masks;
  SpriteDraw phoneLine;
  // Covers the whole view when the player loses a piece of time.
  std::vector<SpriteDraw> noise;
  // Talking heads, by Face.
  std::array<std::vector<SpriteDraw>, 46> faces;
};

// What the rest of the interface needs to know about the game in one step.
struct HudStatus {
  i32 score = 0;
  bool enemies = false;
  bool dead = false;
  // The objective is complete and the car is waiting.
  bool done = false;
  // Nothing but the sign to restart appears after the death of the player.
  bool quiet = false;
  // The rooms of the story do not count points on the screen.
  bool story = false;
  std::string_view hint;
  // Rounds left in the gun and its capacity.
  std::optional<std::pair<i32, i32>> ammo;
  // The knives of the biker. He leaves by motorcycle.
  std::optional<i32> knives = {};
  // He may throw them although nobody counts points here.
  bool armed = false;
  // The player uses a touch screen. Its controls show the rounds, and no key restarts.
  bool touch = false;
  // The player uses a gamepad, so the hints name its buttons.
  std::optional<PadBrand> pad;
};

// Points that rise from a hit in the room. The second line is empty for a single award.
struct ScorePopup {
  std::string title;
  std::string points;
  glm::vec2 position;
  glm::vec2 previous;
  f32 speed = -0.5F;
  f32 scale = 0.6F;
  bool leaving = false;
  f32 phase = 0;
};

enum class CursorAction : u8 { None, Execute, PickUp };

// The interface of objEffector and objScore. It follows the game and never changes it.
class Hud {
public:
  explicit Hud(i32 score = 0) : shownScore_(score) {}

  void step(const HudStatus& status);
  void addPoints(i32 points, glm::vec2 position);
  void addCombo(i32 size, i32 points, glm::vec2 position);
  void showStageClear();
  void showChapterClear();
  // The text must outlive the message.
  void showFind(std::string_view text);
  void showTitle(std::string_view title);

  // The points in the room. An amount below 1 draws them between the previous step and this one.
  void appendPopups(std::vector<SpriteDraw>& draws, const HudArt& art, f32 amount) const;
  // Everything fixed to the view, with the origin in its top-left corner.
  void appendOverlay(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, const Settings& settings) const;
  // The big letters in the middle, such as STAGE CLEAR.
  void appendBanner(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view) const;
  void appendCursor(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 position, CursorAction action, bool locked) const;

  const std::vector<ScorePopup>& popups() const { return popups_; }
  i32 shownScore() const { return shownScore_; }
  std::string scoreText() const;
  // These name the keys as placeholders for withKeys.
  std::string prompt() const;
  // The rounds or the knives that are left, for controls that show them at another place. Empty if he counts neither.
  std::string rounds() const;
  // The signs are those of a touch screen.
  bool touch() const { return status_.touch; }
  // The hints name the buttons of a gamepad.
  std::optional<PadBrand> pad() const { return status_.pad; }
  std::string_view bannerText() const { return banner_ ? banner_->text : std::string_view{}; }
  std::string_view title() const { return titleSteps_ > 0 ? title_ : std::string_view{}; }
  std::string_view hint() const { return status_.hint; }

private:
  struct Banner {
    std::string text;
    bool chapter;
    f32 angle = 0;
    f32 wave = 0;
  };

  std::string ammoText() const;

  HudStatus status_;
  std::vector<ScorePopup> popups_;
  std::optional<Banner> banner_;
  std::string_view title_;
  i32 titleSteps_ = 0;
  i32 shownScore_ = 0;
  bool rising_ = false;
  i32 doneSteps_ = 0;
  // The distance of the bottom-left prompt from the bottom edge. It slides in from below.
  f32 promptHeight_ = -32;
  f32 phase_ = 0;
  i32 steps_ = 0;
};

}
