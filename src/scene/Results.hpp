#pragma once

#include "GmxScene.hpp"

#include <algorithm>

namespace openhotline {

struct KillTally {
  int defeated = 0;
  int points = 0;
};

struct MissionResults {
  KillTally kills;
  int elapsedSteps = 0;

  int timeBonus() const { return std::max(0, 18'000 - elapsedSteps) / 2; }
  int total() const { return kills.points + timeBonus(); }
};

struct ResultsScreen {
  MissionResults summary;
  GmxScene scene;
};

GmxScene loadResultsScene(const std::filesystem::path& path, const MissionResults& summary);

}
