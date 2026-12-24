#pragma once
#include "Chapter.hpp"
#include "GmxScene.hpp"
#include "Letters.hpp"
#include "Mask.hpp"
#include "Settings.hpp"
#include "Text.hpp"
#include <types/types.h>
#include <algorithm>
#include <array>
#include <bitset>
#include <map>
#include <string>
#include <string_view>
#include <utility>

namespace oh {

enum class WeaponKind : i32;

// What the results list one after the other. The play style depends on them.
struct Feat {
  enum class Kind : u8 {
    Exposure, DoubleExposure, TripleExposure, SevereExposure, Execution, DoorSlam, MercyKill, SharpShooter, SneakyShot, DangerousPickup, Combo
  };

  Kind kind;
  // The kills of a combo.
  i32 size = 0;

  bool exposure() const { return kind <= Kind::SevereExposure; }
  // In the current language.
  std::string name() const;

  bool operator==(const Feat&) const = default;
};

enum class PlayStyle : u8 {
  Generic, InvisibleMan, Sadist, Executioner, ComboMaster, ComboSpecialist, ComboTrainee, Chiropractor, DoorMan, Coward, ComboBreaker, Marksman, Exhibitionist
};

std::string_view styleName(PlayStyle style);

struct KillTally {
  i32 defeated = 0;
  i32 points = 0;
};

struct MissionResults {
  KillTally kills;
  i32 elapsedSteps = 0;
  i32 boldness = 0;
  i32 combos = 0;
  i32 flexibility = 0;
  i32 mobility = 0;
  i32 special = 0;
  std::vector<Feat> feats;
  Chapter chapter = Chapter::Metro;
  // The masks that the player has found during the mission. He owns them already.
  std::vector<i32> foundMasks;

  i32 timeBonus() const { return std::max(0, 18'000 - elapsedSteps) / 2; }
  i32 total() const { return kills.points + boldness + combos + timeBonus() + flexibility + mobility + special; }
  i32 maxPoints() const { return chapterInfo(chapter).maxPoints; }
  i32 parScore() const { return ((maxPoints() * 7 + 15 * 250) / (15 * 500)) * 500; }
  i32 gradeRank() const;
  std::string_view grade() const { return gradeName(gradeRank()); }
  // Ranks start at 1.
  static std::string_view gradeName(i32 rank);
  PlayStyle playStyle() const;
  std::array<i32, 7> categories() const;
};

enum class CombatAward {
  MeleeKillArmedEnemy, MeleeKillUnarmedEnemy, PunchExecution, WeaponExecution, HoboBatExecution,
  PunchKnockout, ThrowKnockout, DoorSlam, UnarmedDoorSlam, KnifeThrowKillArmedEnemy, KnifeThrowKillUnarmedEnemy, CarrierKill,
  GunKillArmedEnemy, GunKillUnarmedEnemy, LongShot, WallShot, SplinterExecution,
  ThroatExecution, MercyKill, DogShot, AmbusherShot, PlainShot, UnarmedPoliceShot, BruteShot, DrillExecution, ThrowKill, ChiefShot,
  DangerousPickup
};

class MissionScore {
public:
  // The exposure is the exposureFactor of the room. It is 1 when nobody hunts the player.
  void record(CombatAward award, glm::vec2 position, i32 exposure = 1, i32 bullets = 1);
  // Every kind of weapon counts once for the flexibility.
  void pickUp(WeaponKind weapon);
  // Returns the size of a chain that settles in this step, or zero. The time for the next kill goes down by the tick, see
  // comboTick.
  i32 advanceCombo(f32 tick = 1);
  MissionResults summary(i32 elapsedSteps) const;

  struct Award {
    i32 points;
    glm::vec2 position;
  };
  // The running score on the screen. The results add the bonuses that are only known at the end.
  i32 points() const { return points_; }
  static i32 comboPoints(i32 size) { return (300 + size * 125) * size; }
  // Awards since the last call.
  std::vector<Award> takeAwards() { return std::exchange(awards_, {}); }

private:
  void addPoints(i32 points, glm::vec2 position);
  void recordComboKill(i32 base, i32 boldness, glm::vec2 position);
  void recordKnockout(i32 boldness, glm::vec2 position);
  void recordExposure(i32 exposure);

  KillTally kills_;
  i32 points_ = 0;
  std::vector<Award> awards_;
  i32 boldness_ = 0;
  i32 comboPoints_ = 0;
  i32 comboSize_ = 0;
  f32 comboSteps_ = 0;
  std::bitset<35> pickups_;
  std::vector<glm::vec2> scoringPositions_;
  std::vector<Feat> feats_;
};

// The weapons that the career score unlocks.
inline constexpr i32 weaponLimit = 16;

// The best results of one chapter.
struct ChapterRecord {
  i32 highScore = 0;
  i32 bestGrade = 0;
  bool cleared = false;

  bool operator==(const ChapterRecord&) const = default;
};

struct GameProgress {
  i64 totalScore = 0;
  i32 weapons = 0;
  std::array<ChapterRecord, playableChapters> chapters;
  UnlockedMasks masks{1U << richardMask};
  // The last mask chosen in the menu.
  i32 mask = 0;
  FoundLetters letters;
  // The player has put all letters into their places once.
  bool puzzleSolved = false;

  ChapterRecord& record(Chapter chapter) { return chapters[static_cast<usize>(chapter)]; }
  const ChapterRecord& record(Chapter chapter) const { return chapters[static_cast<usize>(chapter)]; }
  // A chapter opens when the one before it is cleared. The bonus chapters open together with Showdown.
  bool unlocked(usize chapter) const {
    if (chapter >= playableChapters) return false;
    if (chapterInfo(static_cast<Chapter>(chapter)).bonus) return unlocked(static_cast<usize>(Chapter::Showdown));
    return chapter == 0 || chapters[chapter - 1].cleared;
  }

  bool operator==(const GameProgress&) const = default;
};

enum class ResultsPage { Score, Details, Mask, Weapon, Complete };

struct ResultsArt {
  PixelRect view;
  std::map<std::string, Font, std::less<>> fonts;
  std::vector<SpriteDraw> palms;
  std::vector<SpriteDraw> scoreBuildings;
  std::vector<SpriteDraw> houses;
  // By mask number.
  std::vector<SpriteDraw> masks;
  std::vector<SpriteDraw> weapons;
};

ResultsArt loadResultsArt(const std::filesystem::path& directory);

class ResultsScreen {
public:
  ResultsScreen(MissionResults summary, GameProgress progress = {}, bool preview = false, ResultsArt art = {});
  // Nothing but the pages with these new masks, for a chapter without points.
  ResultsScreen(std::vector<i32> masks, GameProgress progress, ResultsArt art);
  bool onlyMasks() const { return onlyMasks_; }

  // Returns true when a page change should start fading.
  bool step(bool held, bool pressed);
  void nextPage();
  ResultsPage followingPage() const;
  // An amount below 1 draws the motion between the previous step and this one.
  // Gets everything that the window shows. See sceneCamera.
  GmxScene scene(f32 fade = 0, f32 amount = 1, glm::vec2 visible = {}, const Settings& settings = {}, std::optional<PadBrand> pad = {}) const;
  PixelRect view() const { return art_.view; }
  ResultsPage page() const { return page_; }
  const GameProgress& progress() const { return progress_; }
  bool preview() const { return preview_; }
  bool canContinue() const;
  bool newMask() const { return !newMasks_.empty(); }
  i32 newWeapons() const { return newWeapons_; }
  std::optional<i64> pointsToNextWeapon() const;
  const std::array<i32, 7>& shownScores() const { return shown_; }
  usize scoreRow() const { return row_; }
  usize shownFeats() const;
  // The weapon flashes in this step.
  bool splashes() const { return splash_; }
  bool rewardRevealed() const { return rewardRevealed_; }
  i32 weaponIndex() const { return firstWeapon_ + weaponOffset_; }

  MissionResults summary;

private:
  static constexpr usize countRows = 6;
  static constexpr i32 rowEntranceLimit = 180;
  static constexpr i32 totalRevealSteps = 40;
  static constexpr i32 featRevealSteps = 11;
  static constexpr i32 gradeSlideSteps = 37;
  static constexpr i32 maskRevealSteps = 36;
  static constexpr i32 weaponRevealSteps = 20;

  void countScore(bool fastForward);
  void appendMaskPage(GmxScene& scene, f32 steps, f32 revealed) const;
  void appendWeaponPage(GmxScene& scene, f32 steps, f32 revealed, f32 amount) const;
  // How far the new weapon has grown, and how bright it flashes.
  std::pair<f32, f32> weaponReveal(f32 revealed) const;
  void scrollWeapons();
  // The mask that the page shows: first the one for a good result, and then those that the player has found.
  usize reward() const { return static_cast<usize>(newMasks_.at(shownMask_)); }

  GameProgress progress_;
  bool preview_;
  bool onlyMasks_ = false;
  ResultsArt art_;
  ResultsPage page_ = ResultsPage::Score;
  std::array<i32, 7> shown_{};
  std::array<i32, 7> targets_;
  usize row_ = 0;
  i32 rowEntrance_ = 0;
  i32 totalTicks_ = 0;
  i32 pageTicks_ = 0;
  std::vector<i32> newMasks_;
  usize shownMask_ = 0;
  // Another mask appears in a flash of white.
  i32 maskFlash_ = 0;
  i32 newWeapons_ = 0;
  i32 firstWeapon_ = 0;
  i32 weaponOffset_ = 0;
  bool rewardRevealed_ = false;
  i32 rewardTicks_ = 0;
  // The place of the first weapon in the row, in a view of the original width.
  f32 weaponScroll_ = 520;
  f32 previousWeaponScroll_ = 520;
  bool splash_ = false;
};

}
