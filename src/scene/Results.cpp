#include "Results.hpp"
#include "Enemy.hpp"
#include "Texts.hpp"
#include <glm/geometric.hpp>
#include <array>
#include <cmath>
#include <utility>

namespace oh {

i32 MissionResults::gradeRank() const {
  // objScoreDetails uses strict comparisons against the unrounded score bands.
  const auto scaled = static_cast<i64>(total()) * 15;
  for (i32 rank = 15; rank >= 3; --rank) {
    if (scaled > maxPoints() * rank) return rank;
  }
  return scaled < maxPoints() ? 1 : 2;
}

std::string_view MissionResults::gradeName(i32 rank) {
  constexpr std::array<std::string_view, 15> grades{
      "F-", "F", "F+", "D-", "D", "D+", "C-", "C", "C+", "B-", "B", "B+", "A-", "A", "A+"};
  return grades[static_cast<usize>(std::clamp(rank, 1, 15) - 1)];
}

std::array<i32, 7> MissionResults::categories() const {
  return {kills.points, boldness, combos, timeBonus(), flexibility, mobility, special};
}

std::string Feat::name() const {
  const auto& words = *texts().results->feats;
  switch (kind) {
    case Kind::Exposure: return words.exposure;
    case Kind::DoubleExposure: return words.double_exposure;
    case Kind::TripleExposure: return words.triple_exposure;
    case Kind::SevereExposure: return words.severe_exposure;
    case Kind::Execution: return words.execution;
    case Kind::DoorSlam: return words.door_slam;
    case Kind::MercyKill: return words.mercy_kill;
    case Kind::SharpShooter: return words.sharp_shooter;
    case Kind::SneakyShot: return words.sneaky_shot;
    case Kind::DangerousPickup: return words.dangerous_pickup;
    case Kind::Combo: return withValue(words.combo, "size", size);
  }
  return {};
}

std::string_view styleName(PlayStyle style) {
  const auto& words = *texts().results->play_styles;
  switch (style) {
    case PlayStyle::Generic: return words.generic;
    case PlayStyle::InvisibleMan: return words.invisible_man;
    case PlayStyle::Sadist: return words.sadist;
    case PlayStyle::Executioner: return words.executioner;
    case PlayStyle::ComboMaster: return words.combo_master;
    case PlayStyle::ComboSpecialist: return words.combo_specialist;
    case PlayStyle::ComboTrainee: return words.combo_trainee;
    case PlayStyle::Chiropractor: return words.chiropractor;
    case PlayStyle::DoorMan: return words.door_man;
    case PlayStyle::Coward: return words.coward;
    case PlayStyle::ComboBreaker: return words.combo_breaker;
    case PlayStyle::Marksman: return words.marksman;
    case PlayStyle::Exhibitionist: return words.exhibitionist;
  }
  return {};
}

// objScoreDetails tests these in the opposite order, and the last match wins there.
PlayStyle MissionResults::playStyle() const {
  const auto count = [&](Feat::Kind kind) { return std::ranges::count(feats, kind, &Feat::kind); };
  const auto exposure = std::ranges::count_if(feats, &Feat::exposure);
  if (exposure == 0) return PlayStyle::InvisibleMan;
  const auto farShots = count(Feat::Kind::SharpShooter);
  if (farShots > 6) return PlayStyle::Coward;
  const auto executions = count(Feat::Kind::Execution);
  if (executions > 10) return PlayStyle::Sadist;
  if (executions > 4) return PlayStyle::Executioner;
  i32 longest = 0;
  for (const auto& feat : feats) longest = std::max(longest, feat.size);
  // GMX looks for "6x" in the names, so it takes a combo of 16 for one of 6.
  if (longest >= 12) return PlayStyle::ComboMaster;
  if (longest >= 8) return PlayStyle::ComboSpecialist;
  if (longest >= 4) return PlayStyle::ComboTrainee;
  if (count(Feat::Kind::MercyKill) > 2) return PlayStyle::Chiropractor;
  if (count(Feat::Kind::DoorSlam) > 4) return PlayStyle::DoorMan;
  if (count(Feat::Kind::SneakyShot) > 1) return PlayStyle::Coward;
  if (count(Feat::Kind::Combo) > 5) return PlayStyle::ComboBreaker;
  if (farShots > 2) return PlayStyle::Marksman;
  if (exposure > 6) return PlayStyle::Exhibitionist;
  return PlayStyle::Generic;
}

void MissionScore::addPoints(i32 points, glm::vec2 position) {
  points_ += points;
  awards_.push_back({points, position});
}

void MissionScore::recordComboKill(i32 base, i32 boldness, glm::vec2 position) {
  addPoints(base + boldness, position);
  ++kills_.defeated;
  kills_.points += base;
  boldness_ += boldness;
  ++comboSize_;
  comboSteps_ = 240;
  scoringPositions_.push_back(position);
}

void MissionScore::recordKnockout(i32 boldness, glm::vec2 position) {
  addPoints(boldness, position);
  boldness_ += boldness;
  comboSteps_ += 100;
  scoringPositions_.push_back(position);
}

void MissionScore::recordExposure(i32 exposure) {
  if (exposure < 2) return;
  constexpr std::array kinds{Feat::Kind::Exposure, Feat::Kind::DoubleExposure, Feat::Kind::TripleExposure, Feat::Kind::SevereExposure};
  feats_.emplace_back(kinds[static_cast<usize>(std::min(5, exposure) - 2)]);
}

void MissionScore::record(CombatAward award, glm::vec2 position, i32 exposure, i32 bullets) {
  switch (award) {
    case CombatAward::MeleeKillArmedEnemy:
      recordComboKill(200, 200 * exposure, position);
      recordExposure(exposure);
      break;
    case CombatAward::MeleeKillUnarmedEnemy:
      // objPlayerMouse sets boldscore here instead of adding to it. Every other award adds, so this one does too.
      recordComboKill(100, 100 * exposure, position);
      break;
    case CombatAward::PunchExecution: recordComboKill(200, 400 * exposure, position); break;
    case CombatAward::WeaponExecution:
      feats_.emplace_back(Feat::Kind::Execution);
      recordComboKill(600, 400 * exposure, position);
      break;
    case CombatAward::DrillExecution:
      feats_.emplace_back(Feat::Kind::Execution);
      recordComboKill(600, 500 * exposure, position);
      break;
    case CombatAward::HoboBatExecution: recordComboKill(600, 400 * exposure, position); break;
    case CombatAward::PunchKnockout: recordKnockout(200 + 400 * exposure, position); break;
    case CombatAward::ThrowKnockout: recordKnockout(300 * exposure, position); break;
    case CombatAward::DoorSlam:
      recordKnockout(180 + 300 * exposure, position);
      feats_.emplace_back(Feat::Kind::DoorSlam);
      break;
    case CombatAward::UnarmedDoorSlam: feats_.emplace_back(Feat::Kind::DoorSlam); break;
    case CombatAward::KnifeThrowKillUnarmedEnemy:
      addPoints(300 * exposure, position);
      boldness_ += 300 * exposure;
      ++kills_.defeated;
      break;
    case CombatAward::KnifeThrowKillArmedEnemy:
      addPoints(800 * exposure, position);
      ++kills_.defeated;
      break;
    case CombatAward::CarrierKill: ++kills_.defeated; break;
    case CombatAward::GunKillArmedEnemy:
      recordComboKill(100, 80 * exposure, position);
      recordExposure(exposure);
      break;
    case CombatAward::GunKillUnarmedEnemy:
      recordComboKill(100, 40 * exposure, position);
      recordExposure(exposure);
      break;
    case CombatAward::ThroatExecution:
      feats_.emplace_back(Feat::Kind::Execution);
      recordComboKill(200, 400 * exposure, position);
      break;
    case CombatAward::MercyKill:
      feats_.emplace_back(Feat::Kind::MercyKill);
      recordComboKill(800, 400 * exposure, position);
      break;
    case CombatAward::SplinterExecution:
      feats_.emplace_back(Feat::Kind::Execution);
      recordComboKill(200, 800 + 400 * exposure, position);
      break;
    case CombatAward::AmbusherShot:
      recordComboKill(100 + 20 * bullets, 80 * exposure, position);
      recordExposure(exposure);
      break;
    case CombatAward::BruteShot:
      recordComboKill(500 + 20 * bullets, 150 * exposure, position);
      recordExposure(exposure);
      break;
    case CombatAward::ChiefShot: {
      // Everybody who hunts the player makes the whole kill worth as much again.
      const auto base = 2'000 + 20 * bullets;
      recordComboKill(base, base * (exposure - 1), position);
      break;
    }
    // A shot policeman, waiter or guest of the hotel brings points for every bullet, but he is no feat.
    case CombatAward::PlainShot: recordComboKill(100 + 20 * bullets, 80 * exposure, position); break;
    case CombatAward::UnarmedPoliceShot: recordComboKill(100 + 20 * bullets, 40 * exposure, position); break;
    case CombatAward::DogShot:
      recordComboKill(100 + 20 * bullets, 200 * exposure, position);
      recordExposure(exposure);
      break;
    case CombatAward::ThrowKill: recordComboKill(300, 500 * exposure, position); break;
    case CombatAward::LongShot: feats_.emplace_back(Feat::Kind::SharpShooter); break;
    case CombatAward::WallShot: feats_.emplace_back(Feat::Kind::SneakyShot); break;
    case CombatAward::DangerousPickup:
      addPoints(60 * exposure, position);
      feats_.emplace_back(Feat::Kind::DangerousPickup);
      break;
  }
}

void MissionScore::pickUp(WeaponKind weapon) {
  const auto index = static_cast<i32>(weapon);
  if (index >= 0 && index < static_cast<i32>(pickups_.size())) pickups_.set(static_cast<usize>(index));
}

i32 MissionScore::advanceCombo(f32 tick) {
  // scrScoreDrawStory clamps the timer before ticking and settles the chain after it expires.
  if (comboSize_ == 0) {
    comboSteps_ = 0;
  } else if (comboSteps_ > 0) {
    comboSteps_ = std::min(comboSteps_, 120.0F) - tick;
  } else {
    if (comboSize_ > 1) {
      comboPoints_ += comboPoints(comboSize_);
      points_ += comboPoints(comboSize_);
      feats_.emplace_back(Feat::Kind::Combo, comboSize_);
    }
    return std::exchange(comboSize_, 0);
  }
  return 0;
}

MissionResults MissionScore::summary(i32 elapsedSteps) const {
  i32 mobility = 0;
  if (!scoringPositions_.empty()) {
    glm::dvec2 center{0, 0};
    for (const auto position : scoringPositions_) center += glm::dvec2(position);
    center /= static_cast<f64>(scoringPositions_.size());
    for (const auto position : scoringPositions_) {
      mobility += 2 * static_cast<i32>(std::floor(glm::distance(center, glm::dvec2(position))));
    }
  }
  // The Metro GMX initializes specialscore to zero and has no event awarding it.
  return {kills_, elapsedSteps, boldness_, comboPoints_, 500 * static_cast<i32>(pickups_.count()), mobility, 0, feats_};
}

namespace {

constexpr i32 weaponInterval = 50'000;

}

ResultsScreen::ResultsScreen(MissionResults result, GameProgress progress, bool preview, ResultsArt art)
    : summary(std::move(result)), progress_(progress), preview_(preview), art_(std::move(art)),
      targets_(summary.categories()), firstWeapon_(std::clamp(progress.weapons, 0, weaponLimit)) {
  progress_.weapons = firstWeapon_;
  progress_.totalScore += summary.total();
  auto& record = progress_.record(summary.chapter);
  record.highScore = std::max(record.highScore, summary.total());
  record.bestGrade = std::max(record.bestGrade, summary.gradeRank());
  // objScoreDetails uses its own 5000-point check and requires at least a C-.
  const auto reward = chapterInfo(summary.chapter).mask;
  if (!progress_.masks.test(static_cast<usize>(reward)) && summary.total() >= 5'000 && summary.gradeRank() >= 7) newMasks_.push_back(reward);
  newMasks_.insert(newMasks_.end(), summary.foundMasks.begin(), summary.foundMasks.end());
  for (i32 index = firstWeapon_; index < std::min(weaponLimit, firstWeapon_ + 2); ++index) {
    const auto threshold = (index + 1) * weaponInterval;
    // Only two at a time. In the source the others are lost, and no weapon ever follows them.
    if (progress_.totalScore > threshold) newWeapons_ = index - firstWeapon_ + 1;
  }
}

ResultsScreen::ResultsScreen(std::vector<i32> masks, GameProgress progress, ResultsArt art)
    : progress_(progress), preview_(false), onlyMasks_(true), art_(std::move(art)), page_(ResultsPage::Mask), targets_{}, newMasks_(std::move(masks)) {}

void ResultsScreen::countScore(bool fastForward) {
  // objScoreStats counts the first six. Special is included in the total.
  if (row_ < countRows) {
    if (rowEntrance_ < rowEntranceLimit) {
      rowEntrance_ += fastForward ? 10 : 4;
      return;
    }
    auto& shown = shown_[row_];
    const i32 remaining = targets_[row_] - shown;
    if (fastForward || remaining <= 5) shown = targets_[row_];
    else if (remaining > 200) shown += 100;
    else if (remaining > 100) shown += 10;
    else shown += 5;
    if (shown != targets_[row_]) return;
    ++row_;
    rowEntrance_ = row_ < countRows ? (fastForward ? 10 : 4) : 0;
  }
  if (row_ == countRows) {
    shown_.back() = targets_.back();
    totalTicks_ = std::min(totalRevealSteps, totalTicks_ + 1);
  }
}

usize ResultsScreen::shownFeats() const {
  return std::min(summary.feats.size(), static_cast<usize>(pageTicks_ / featRevealSteps));
}

bool ResultsScreen::canContinue() const {
  switch (page_) {
    case ResultsPage::Score: return totalTicks_ == totalRevealSteps;
    case ResultsPage::Details: return pageTicks_ >= static_cast<i32>(summary.feats.size()) * featRevealSteps + gradeSlideSteps;
    case ResultsPage::Mask: return !rewardRevealed_ || rewardTicks_ >= maskRevealSteps;
    case ResultsPage::Weapon: return !rewardRevealed_ || rewardTicks_ >= weaponRevealSteps;
    case ResultsPage::Complete: return false;
  }
  return false;
}

bool ResultsScreen::step(bool held, bool pressed) {
  const bool ready = canContinue();
  ++pageTicks_;
  splash_ = false;
  if (page_ == ResultsPage::Weapon) scrollWeapons();
  switch (page_) {
    case ResultsPage::Score: countScore(held || pressed); break;
    case ResultsPage::Details: break;
    case ResultsPage::Mask:
    case ResultsPage::Weapon:
      if (rewardRevealed_) ++rewardTicks_;
      maskFlash_ = std::max(0, maskFlash_ - 1);
      splash_ = page_ == ResultsPage::Weapon && weaponOffset_ == 0 && rewardTicks_ == weaponRevealSteps;
      if (pressed && !rewardRevealed_) {
        rewardRevealed_ = true;
        if (page_ == ResultsPage::Mask) progress_.masks.set(reward());
        else ++progress_.weapons;
        return false;
      }
      if (pressed && ready && page_ == ResultsPage::Mask && shownMask_ + 1 < newMasks_.size()) {
        ++shownMask_;
        maskFlash_ = 10;
        progress_.masks.set(reward());
        return false;
      }
      if (pressed && ready && page_ == ResultsPage::Weapon && weaponOffset_ + 1 < newWeapons_) {
        ++weaponOffset_;
        ++progress_.weapons;
        rewardTicks_ = 0;
        splash_ = true;
        return false;
      }
      break;
    case ResultsPage::Complete: return false;
  }
  return pressed && ready;
}

ResultsPage ResultsScreen::followingPage() const {
  const auto afterMask = newWeapons_ > 0 ? ResultsPage::Weapon : ResultsPage::Complete;
  switch (page_) {
    case ResultsPage::Score: return ResultsPage::Details;
    case ResultsPage::Details: return newMask() ? ResultsPage::Mask : afterMask;
    case ResultsPage::Mask: return afterMask;
    case ResultsPage::Weapon:
    case ResultsPage::Complete: return ResultsPage::Complete;
  }
  return ResultsPage::Complete;
}

void ResultsScreen::nextPage() {
  if (page_ == ResultsPage::Complete) return;
  if (page_ == ResultsPage::Details) progress_.record(summary.chapter).cleared = true;
  page_ = followingPage();
  pageTicks_ = 0;
  rewardRevealed_ = false;
  rewardTicks_ = 0;
}

std::optional<i64> ResultsScreen::pointsToNextWeapon() const {
  if (progress_.weapons >= weaponLimit) return std::nullopt;
  return std::max<i64>(0, (progress_.weapons + 1) * weaponInterval - progress_.totalScore);
}

}
