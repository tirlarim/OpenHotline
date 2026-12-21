#include "Room.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <iterator>

namespace oh {

void RoomState::startNoise(i32 steps) {
  if (!noisy()) sounds.push_back(Sound::Noise);
  noise = std::max(noise, steps);
}

RoomGeometry Room::geometry(const RoomState& state) const {
  if (state.opened) return {state.opened->obstacles, state.opened->collisions, state.opened->navigation};
  return {obstacles, collisions, navigation};
}

std::vector<std::optional<CollisionShape>> Room::turnedShapes(std::span<const CollisionBox> list) const {
  std::vector<std::optional<CollisionShape>> shapes(list.size());
  for (usize index = 0; index < list.size(); ++index) {
    const auto found = std::ranges::find(turnedObstacles, list[index], &TurnedObstacle::bounds);
    if (found != turnedObstacles.end()) shapes[index] = found->shape;
  }
  return shapes;
}

void Room::updateGeometry(RoomState& state) const {
  std::vector<CollisionBox> open;
  for (usize index = 0; index < doors.size(); ++index) {
    if (doors[index].solid && state.doors[index].unlocked) open.push_back(doors[index].bounds);
  }
  for (usize index = 0; index < elevators.size(); ++index) {
    if (state.elevators[index].open()) open.push_back(elevators[index].gate);
  }
  for (usize index = 0; index < glass.size(); ++index) {
    if (state.crushedGlass[index]) open.push_back(glass[index].bounds);
  }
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
  next->obstacles.append_range(shape.closed);
  next->collisions = CollisionWorld(next->obstacles, turnedShapes(next->obstacles));
  if (clearance > 0) {
    next->navigation = NavigationGrid(scenery.camera.width, scenery.camera.height, next->obstacles, clearance);
  }
  state.opened = std::move(next);
}

void Room::unlockDoors(RoomState& state) const {
  bool opens = false;
  for (usize index = 0; index < state.doors.size(); ++index) {
    if (!state.doors[index].locked(doors[index])) continue;
    state.doors[index].unlocked = opens = true;
  }
  if (opens) updateGeometry(state);
}

void Room::barDoors(RoomState& state, bool barred) const {
  for (auto& door : state.doors) {
    if (barred) door = {};
    door.barred = barred;
  }
  updateGeometry(state);
}

bool Room::low(const CollisionBox& obstacle) const {
  // The boss has pushed his chair back, so it is not in the list any more.
  if (std::ranges::any_of(slidingFurniture, [&](const CollisionBox& box) { return box.left == obstacle.left && box.right == obstacle.right; })) return true;
  return std::ranges::contains(lowObstacles, obstacle);
}

bool Room::obstructs(const CollisionBox& obstacle, const CollisionShape& shape) const {
  if (!overlaps(shape, obstacle)) return false;
  const auto parked = std::ranges::find(carBodies, obstacle, &CarBody::bounds);
  return parked != carBodies.end() ? overlaps(shape, parked->shape) : !low(obstacle);
}

CollisionBox Room::area() const {
  CollisionBox box{0, 0, static_cast<f32>(scenery.camera.width), static_cast<f32>(scenery.camera.height)};
  for (const auto& elevator : elevators) {
    const auto& cabin = elevator.inside;
    box = {std::min(box.left, cabin.left), std::min(box.top, cabin.top), std::max(box.right, cabin.right), std::max(box.bottom, cabin.bottom)};
  }
  return box;
}

CollisionBox Room::ground() const {
  const auto box = area();
  if (!car) return box;
  // scrPlayerMoveKeyboard keeps the player within 64 pixels of the room.
  constexpr f32 margin = 64;
  const auto& parked = car->boardingBounds;
  return {std::clamp(parked.left, box.left - margin, box.left), std::clamp(parked.top, box.top - margin, box.top),
          std::clamp(parked.right, box.right, box.right + margin), std::clamp(parked.bottom, box.bottom, box.bottom + margin)};
}

glm::vec2 Room::arrivalFrom(const std::filesystem::path& previous, glm::vec2 left) const {
  const Stairway* nearest = nullptr;
  for (const auto& stairway : stairs) {
    if (stairway.destination.filename() != previous.filename()) continue;
    if (!nearest || glm::distance(stairway.arrival, left) < glm::distance(nearest->arrival, left)) nearest = &stairway;
  }
  return nearest ? nearest->arrival : spawn;
}

}
