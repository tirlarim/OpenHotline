#include "WalkRoom.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <iterator>

namespace openhotline {

WalkGeometry WalkRoom::geometry(const WalkRoomState& state) const {
  if (train && state.train && !state.train->solid) return {train->openObstacles, train->openNavigation};
  if (state.opened) return {state.opened->obstacles, state.opened->navigation};
  return {obstacles, navigation};
}

void WalkRoom::updateGeometry(WalkRoomState& state) const {
  std::vector<CollisionBox> open;
  for (usize index = 0; index < doors.size(); ++index) {
    if (doors[index].solid && state.doors[index].unlocked) open.push_back(doors[index].bounds);
  }
  auto next = std::make_shared<OpenedGeometry>();
  std::ranges::remove_copy_if(obstacles, std::back_inserter(next->obstacles), [&](const CollisionBox& box) {
    return std::ranges::contains(open, box);
  });
  if (!enemies.empty()) {
    next->navigation = NavigationGrid(scenery.camera.width, scenery.camera.height, next->obstacles, clearance);
  }
  state.opened = std::move(next);
}

bool WalkRoom::low(const CollisionBox& obstacle) const {
  return std::ranges::contains(lowObstacles, obstacle);
}

CollisionBox WalkRoom::ground() const {
  CollisionBox box{0, 0, static_cast<f32>(scenery.camera.width), static_cast<f32>(scenery.camera.height)};
  if (!car) return box;
  const auto& parked = car->boardingBounds;
  if (parked.bottom <= box.top) box.top = parked.top;
  if (parked.top >= box.bottom) box.bottom = parked.bottom;
  if (parked.right <= box.left) box.left = parked.left;
  if (parked.left >= box.right) box.right = parked.right;
  return box;
}

glm::vec2 WalkRoom::arrivalFrom(const std::filesystem::path& previous, glm::vec2 left) const {
  const Stairway* nearest = nullptr;
  for (const auto& stairway : stairs) {
    if (stairway.destination.filename() != previous.filename()) continue;
    if (!nearest || glm::distance(stairway.arrival, left) < glm::distance(nearest->arrival, left)) nearest = &stairway;
  }
  return nearest ? nearest->arrival : spawn;
}

}
