#include "Results.hpp"
#include "Enemy.hpp"

#include <glm/geometric.hpp>

#include <array>
#include <cmath>
#include <utility>

namespace openhotline {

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

std::string_view MissionResults::playStyle() const {
  const auto count = [&](std::string_view text) {
    return std::ranges::count_if(feats, [&](const std::string& feat) { return feat.contains(text); });
  };
  const auto exposure = count("Exposure");
  if (exposure == 0) return "INVISIBLE MAN";
  const auto executions = count("Execution");
  if (executions > 10) return "SADIST";
  if (executions > 4) return "EXECUTIONER";
  const auto comboIn = [&](i32 first, i32 last) {
    for (i32 size = first; size <= last; ++size) {
      if (count(std::to_string(size) + "x combo") > 0) return true;
    }
    return false;
  };
  if (comboIn(12, 15)) return "COMBO MASTER";
  if (comboIn(8, 11)) return "COMBO SPECIALIST";
  if (comboIn(4, 7)) return "COMBO TRAINEE";
  if (count("Door Slam") > 4) return "DOOR MAN";
  if (count("x combo") > 5) return "COMBO BREAKER";
  if (exposure > 6) return "EXHIBITIONIST";
  return "GENERIC";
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
  constexpr std::array names{"Exposure", "Double Exposure", "Triple Exposure", "Severe Exposure"};
  feats_.emplace_back(names[static_cast<usize>(std::min(5, exposure) - 2)]);
}

void MissionScore::record(CombatAward award, glm::vec2 position, i32 exposure) {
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
      feats_.emplace_back("Execution");
      recordComboKill(600, 400 * exposure, position);
      break;
    case CombatAward::HoboBatExecution: recordComboKill(600, 400 * exposure, position); break;
    case CombatAward::PunchKnockout: recordKnockout(200 + 400 * exposure, position); break;
    case CombatAward::ThrowKnockout: recordKnockout(300 * exposure, position); break;
    case CombatAward::DoorSlam:
      recordKnockout(180 + 300 * exposure, position);
      feats_.emplace_back("Door Slam");
      break;
    case CombatAward::UnarmedDoorSlam: feats_.emplace_back("Door Slam"); break;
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
    case CombatAward::GunKillUnarmedEnemy: recordComboKill(100, 40 * std::max(1, exposure), position); break;
    case CombatAward::ThroatExecution:
      feats_.emplace_back("Execution");
      recordComboKill(200, 400 * exposure, position);
      break;
    case CombatAward::MercyKill:
      feats_.emplace_back("Mercy Kill");
      recordComboKill(800, 400 * exposure, position);
      break;
    case CombatAward::SplinterExecution:
      feats_.emplace_back("Execution");
      recordComboKill(200, 800 + 400 * exposure, position);
      break;
    case CombatAward::LongShot: feats_.emplace_back("Sharp Shooter"); break;
    case CombatAward::WallShot: feats_.emplace_back("Sneaky Shot"); break;
  }
}

void MissionScore::pickUp(WeaponKind weapon, glm::vec2 position, i32 exposure) {
  if (exposure > 0) {
    addPoints(60 * exposure, position);
    feats_.emplace_back("Dangerous Pickup");
  }
  const auto index = static_cast<i32>(weapon);
  if (index >= 0 && index < static_cast<i32>(pickups_.size())) pickups_.set(static_cast<usize>(index));
}

i32 MissionScore::advanceCombo() {
  // scrScoreDrawStory clamps the timer before ticking and settles the chain after it expires.
  if (comboSize_ == 0) {
    comboSteps_ = 0;
  } else if (comboSteps_ > 0) {
    comboSteps_ = std::min(comboSteps_, 120) - 1;
  } else {
    if (comboSize_ > 1) {
      comboPoints_ += comboPoints(comboSize_);
      points_ += comboPoints(comboSize_);
      feats_.push_back(std::to_string(comboSize_) + "x combo");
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

constexpr i32 weaponLimit = 16;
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
    if (progress.totalScore < threshold && progress_.totalScore > threshold) newWeapons_ = index - firstWeapon_ + 1;
  }
}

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
