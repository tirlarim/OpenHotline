#include "Results.hpp"
#include "Enemy.hpp"

#include <glm/geometric.hpp>

#include <array>
#include <cmath>

namespace openhotline {

std::string_view MissionResults::grade() const {
  // objScoreDetails uses strict comparisons against the unrounded score bands.
  constexpr std::array<std::string_view, 13> grades{
      "F+", "D-", "D", "D+", "C-", "C", "C+", "B-", "B", "B+", "A-", "A", "A+"};
  const auto scaled = static_cast<std::int64_t>(total()) * 15;
  for (std::size_t index = grades.size(); index > 0; --index) {
    if (scaled > maxPoints * static_cast<int>(index + 2)) return grades[index - 1];
  }
  return scaled < maxPoints ? "F-" : "F";
}

void MissionScore::recordComboKill(int base, int boldness, glm::vec2 position) {
  ++kills_.defeated;
  kills_.points += base;
  boldness_ += boldness;
  ++comboSize_;
  comboSteps_ = 240;
  scoringPositions_.push_back(position);
}

void MissionScore::recordKnockout(int boldness, glm::vec2 position) {
  boldness_ += boldness;
  comboSteps_ += 100;
  scoringPositions_.push_back(position);
}

void MissionScore::record(CombatAward award, glm::vec2 position, int exposure) {
  switch (award) {
    case CombatAward::MeleeKillArmedEnemy: recordComboKill(200, 200 * exposure, position); break;
    case CombatAward::MeleeKillUnarmedEnemy:
      // The armed strike branch in objPlayerMouse replaces boldscore for an unarmed victim.
      boldness_ = 0;
      recordComboKill(100, 100 * exposure, position);
      break;
    case CombatAward::PunchExecution: recordComboKill(200, 400 * exposure, position); break;
    case CombatAward::WeaponExecution: recordComboKill(600, 400 * exposure, position); break;
    case CombatAward::PunchKnockout: recordKnockout(200 + 400 * exposure, position); break;
    case CombatAward::ThrowKnockout: recordKnockout(300 * exposure, position); break;
    case CombatAward::DoorSlam: recordKnockout(180 + 300 * exposure, position); break;
    case CombatAward::KnifeThrowKillUnarmedEnemy:
      boldness_ += 300 * exposure;
      ++kills_.defeated;
      break;
    case CombatAward::KnifeThrowKillArmedEnemy:
    case CombatAward::CarrierKill: ++kills_.defeated; break;
  }
}

void MissionScore::pickUp(WeaponKind weapon) {
  const auto index = static_cast<int>(weapon);
  if (index >= 0 && index < static_cast<int>(pickups_.size())) pickups_.set(static_cast<std::size_t>(index));
}

void MissionScore::advanceCombo() {
  // scrScoreDrawStory clamps the timer before ticking and settles the chain after it expires.
  if (comboSize_ == 0) {
    comboSteps_ = 0;
  } else if (comboSteps_ > 0) {
    comboSteps_ = std::min(comboSteps_, 120) - 1;
  } else {
    if (comboSize_ > 1) comboPoints_ += (300 + comboSize_ * 125) * comboSize_;
    comboSize_ = 0;
  }
}

MissionResults MissionScore::summary(int elapsedSteps) const {
  int mobility = 0;
  if (!scoringPositions_.empty()) {
    glm::dvec2 center{0, 0};
    for (const auto position : scoringPositions_) center += glm::dvec2(position);
    center /= static_cast<double>(scoringPositions_.size());
    for (const auto position : scoringPositions_) {
      mobility += 2 * static_cast<int>(std::floor(glm::distance(center, glm::dvec2(position))));
    }
  }
  // The Metro GMX initializes specialscore to zero and has no event awarding it.
  return {kills_, elapsedSteps, boldness_, comboPoints_, 500 * static_cast<int>(pickups_.count()), mobility, 0};
}

}
