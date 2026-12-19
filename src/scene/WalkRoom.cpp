#include "WalkRoom.hpp"

namespace openhotline {

WalkGeometry WalkRoom::geometry(const WalkRoomState& state) const {
  if (train && state.train && !state.train->solid) return {train->openObstacles, train->openNavigation};
  return {obstacles, navigation};
}

glm::vec2 WalkRoom::arrivalFrom(const std::filesystem::path& previous) const {
  if (stairs && stairs->destination.filename() == previous.filename()) return stairs->arrival;
  return spawn;
}

}
