#include "WalkRoom.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <iterator>

namespace oh {

void WalkRoomState::startNoise(i32 steps) {
  if (!noisy()) sounds.push_back(Sound::Noise);
  noise = std::max(noise, steps);
}

WalkGeometry WalkRoom::geometry(const WalkRoomState& state) const {
  if (state.opened) return {state.opened->obstacles, state.opened->navigation};
  return {obstacles, navigation};
}

void WalkRoom::updateGeometry(WalkRoomState& state) const {
  std::vector<CollisionBox> open;
  for (usize index = 0; index < doors.size(); ++index) {
    if (doors[index].solid && state.doors[index].unlocked) open.push_back(doors[index].bounds);
  }
  for (usize index = 0; index < elevators.size(); ++index) {
    if (state.elevators[index].open()) open.push_back(elevators[index].gate);
  }
  if (producer && state.producer) open.push_back(producer->gateBounds);
  for (usize index = 0; index < glass.size(); ++index) {
    if (state.crushedGlass[index]) open.push_back(glass[index].bounds);
  }
  if (shop && state.story && state.story->threat != StoryState::Threat::Present) {
    std::ranges::copy_if(shop->gang, std::back_inserter(open), [&](const CollisionBox& box) {
      return state.story->threat == StoryState::Threat::None || box != shop->victim;
    });
  }
  if (wardrobe && wardrobe->tape && state.wardrobe && state.wardrobe->tapeTorn) open.push_back(wardrobe->tape->bounds);
  // Nobody runs into a man who is not there yet.
  if (delusion && state.delusion && !state.delusion->vanished()) open.push_back(delusion->strangerBounds);
  RoomShape shape;
  for (const auto& scene : state.scenes) scene->reshape(shape);
  open.append_range(shape.opened);
  auto next = std::make_shared<OpenedGeometry>();
  std::ranges::remove_copy_if(obstacles, std::back_inserter(next->obstacles), [&](const CollisionBox& box) {
    return std::ranges::contains(open, box);
  });
  for (usize index = 0; index < doors.size(); ++index) {
    if (state.doors[index].barred) next->obstacles.push_back(doors[index].bounds);
  }
  if (producer && state.producer) next->obstacles.push_back(producer->chairBounds);
  if (raid && state.raid->phase != RaidPhase::Waiting) std::ranges::transform(raid->vehicles, std::back_inserter(next->obstacles), &RaidArt::Vehicle::bounds);
  next->obstacles.append_range(shape.closed);
  if (hall && state.hall && state.hall->chairShift != 0) {
    const auto& chair = hall->chairBounds;
    std::erase(next->obstacles, chair);
    next->obstacles.push_back({chair.left, chair.top + state.hall->chairShift, chair.right, chair.bottom + state.hall->chairShift});
  }
  if (!enemies.empty() || hall || phoneRaid) {
    next->navigation = NavigationGrid(scenery.camera.width, scenery.camera.height, next->obstacles, clearance);
  }
  state.opened = std::move(next);
}

void WalkRoom::unlockDoors(WalkRoomState& state) const {
  bool opens = false;
  for (usize index = 0; index < state.doors.size(); ++index) {
    if (!state.doors[index].locked(doors[index])) continue;
    state.doors[index].unlocked = opens = true;
  }
  if (opens) updateGeometry(state);
}

void WalkRoom::barDoors(WalkRoomState& state, bool barred) const {
  for (auto& door : state.doors) {
    if (barred) door = {};
    door.barred = barred;
  }
  updateGeometry(state);
}

bool WalkRoom::low(const CollisionBox& obstacle) const {
  // The boss has pushed his chair back, so it is not in the list any more.
  if (hall && obstacle.left == hall->chairBounds.left && obstacle.right == hall->chairBounds.right) return true;
  return std::ranges::contains(lowObstacles, obstacle);
}

CollisionBox WalkRoom::area() const {
  CollisionBox box{0, 0, static_cast<f32>(scenery.camera.width), static_cast<f32>(scenery.camera.height)};
  for (const auto& elevator : elevators) {
    const auto& cabin = elevator.inside;
    box = {std::min(box.left, cabin.left), std::min(box.top, cabin.top), std::max(box.right, cabin.right), std::max(box.bottom, cabin.bottom)};
  }
  return box;
}

CollisionBox WalkRoom::ground() const {
  const auto box = area();
  if (!car) return box;
  // scrPlayerMoveKeyboard keeps the player within 64 pixels of the room.
  constexpr f32 margin = 64;
  const auto& parked = car->boardingBounds;
  return {std::clamp(parked.left, box.left - margin, box.left), std::clamp(parked.top, box.top - margin, box.top),
          std::clamp(parked.right, box.right, box.right + margin), std::clamp(parked.bottom, box.bottom, box.bottom + margin)};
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
