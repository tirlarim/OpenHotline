#pragma once

#include "GmxScene.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <map>
#include <string>
#include <string_view>

namespace openhotline {

enum class WeaponKind : int;

struct KillTally {
  int defeated = 0;
  int points = 0;
};

struct MissionResults {
  KillTally kills;
  int elapsedSteps = 0;
  int boldness = 0;
  int combos = 0;
  int flexibility = 0;
  int mobility = 0;
  int special = 0;
  std::vector<std::string> feats;

  int timeBonus() const { return std::max(0, 18'000 - elapsedSteps) / 2; }
  int total() const { return kills.points + boldness + combos + timeBonus() + flexibility + mobility + special; }
  static constexpr int maxPoints = 28'000;
  static constexpr int parScore = ((maxPoints * 7 + 15 * 250) / (15 * 500)) * 500;
  int gradeRank() const;
  std::string_view grade() const;
  std::string_view playStyle() const;
  std::array<int, 7> categories() const;
};

enum class CombatAward {
  MeleeKillArmedEnemy, MeleeKillUnarmedEnemy, PunchExecution, WeaponExecution, HoboBatExecution,
  PunchKnockout, ThrowKnockout, DoorSlam, UnarmedDoorSlam, KnifeThrowKillArmedEnemy, KnifeThrowKillUnarmedEnemy, CarrierKill
};

class MissionScore {
public:
  void record(CombatAward award, glm::vec2 position, int exposure = 0);
  void pickUp(WeaponKind weapon);
  void advanceCombo();
  MissionResults summary(int elapsedSteps) const;

private:
  void recordComboKill(int base, int boldness, glm::vec2 position);
  void recordKnockout(int boldness, glm::vec2 position);

  KillTally kills_;
  int boldness_ = 0;
  int comboPoints_ = 0;
  int comboSize_ = 0;
  int comboSteps_ = 0;
  std::bitset<35> pickups_;
  std::vector<glm::vec2> scoringPositions_;
  std::vector<std::string> feats_;
};

struct MetroProgress {
  std::int64_t totalScore = 0;
  int highScore = 0;
  int bestGrade = 0;
  int weapons = 0;
  bool metroCleared = false;
  bool rasmus = false;

  bool operator==(const MetroProgress&) const = default;
};

enum class ResultsPage { Score, Details, Mask, Weapon, Complete };

struct ResultsArt {
  struct Glyph { PixelRect source; float advance; float offset; };
  struct Font { std::filesystem::path texture; std::map<int, Glyph> glyphs; };

  PixelRect view;
  std::map<std::string, Font, std::less<>> fonts;
  std::vector<SpriteDraw> palms;
  std::vector<SpriteDraw> scoreBuildings;
  std::vector<SpriteDraw> houses;
  SpriteDraw rasmus;
  std::vector<SpriteDraw> weapons;
};

ResultsArt loadResultsArt(const std::filesystem::path& directory);

class ResultsScreen {
public:
  ResultsScreen(MissionResults summary, MetroProgress progress = {}, bool preview = false, ResultsArt art = {});

  // Returns true when a page change should start fading.
  bool step(bool held, bool pressed);
  void nextPage();
  GmxScene scene(float fade = 0) const;
  bool hasColorFade() const { return page_ == ResultsPage::Score || page_ == ResultsPage::Details; }
  PixelRect view() const { return art_.view; }
  ResultsPage page() const { return page_; }
  const MetroProgress& progress() const { return progress_; }
  bool preview() const { return preview_; }
  bool canContinue() const;
  bool newMask() const { return newMask_; }
  int newWeapons() const { return newWeapons_; }
  std::optional<std::int64_t> pointsToNextWeapon() const;
  const std::array<int, 7>& shownScores() const { return shown_; }
  std::size_t scoreRow() const { return row_; }
  std::size_t shownFeats() const;
  bool rewardRevealed() const { return rewardRevealed_; }
  int weaponIndex() const { return firstWeapon_ + weaponOffset_; }

  MissionResults summary;

private:
  static constexpr std::size_t countRows = 6;
  static constexpr int rowEntranceLimit = 180;
  static constexpr int totalRevealSteps = 40;
  static constexpr int featRevealSteps = 11;
  static constexpr int gradeSlideSteps = 37;
  static constexpr int maskRevealSteps = 36;
  static constexpr int weaponRevealSteps = 20;

  void countScore(bool fastForward);

  MetroProgress progress_;
  bool preview_;
  ResultsArt art_;
  ResultsPage page_ = ResultsPage::Score;
  std::array<int, 7> shown_{};
  std::array<int, 7> targets_;
  std::size_t row_ = 0;
  int rowEntrance_ = 0;
  int totalTicks_ = 0;
  int pageTicks_ = 0;
  bool newMask_ = false;
  int newWeapons_ = 0;
  int firstWeapon_ = 0;
  int weaponOffset_ = 0;
  bool rewardRevealed_ = false;
  int rewardTicks_ = 0;
};

}
