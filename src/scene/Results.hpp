#pragma once

#include "GmxScene.hpp"

#include <algorithm>
#include <bitset>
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

  int timeBonus() const { return std::max(0, 18'000 - elapsedSteps) / 2; }
  int total() const { return kills.points + boldness + combos + timeBonus() + flexibility + mobility + special; }
  static constexpr int maxPoints = 28'000;
  static constexpr int parScore = ((maxPoints * 7 + 15 * 250) / (15 * 500)) * 500;
  std::string_view grade() const;
};

enum class CombatAward {
  MeleeKillArmedEnemy, MeleeKillUnarmedEnemy, PunchExecution, WeaponExecution,
  PunchKnockout, ThrowKnockout, DoorSlam, KnifeThrowKillArmedEnemy, KnifeThrowKillUnarmedEnemy, CarrierKill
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
};

struct ResultsScreen {
  MissionResults summary;
  GmxScene scene;
};

GmxScene loadResultsScene(const std::filesystem::path& path, const MissionResults& summary);

}
