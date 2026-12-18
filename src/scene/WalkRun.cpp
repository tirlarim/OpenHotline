#include "WalkRun.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace openhotline {

WalkRun::WalkRun(std::filesystem::path path)
    : path_(std::move(path)), room_(loadWalkRoom(path_)), player_(room_, room_.spawn), retry_(player_) {}

bool WalkRun::step(const WalkInput& input, bool useCar) {
  // objEffector decreases amount by 10 on exit and restores it by 5 on entry.
  if (leaving_) {
    player_.stepStairs();
    fade_ = std::min(fadeLimit, fade_ + 10);
    if (fade_ < fadeLimit) return false;
    travel(room_.stairs->destination);
    leaving_ = false;
    return true;
  }

  fade_ = std::max(0, fade_ - 5);
  player_.step(input);
  if (fade_ > 0) return false;
  if (player_.stairsContact()) {
    leaving_ = true;
  } else if (const auto* car = player_.nearbyExit(); useCar && car) {
    travel(car->destination);
    return true;
  }
  return false;
}

void WalkRun::travel(std::filesystem::path nextPath) {
  auto nextRoom = loadWalkRoom(nextPath);
  auto spawn = nextRoom.arrivalFrom(path_);
  if (leaving_) {
    // Both rooms share the same stairwell lane. Fall back to the landing center if the lane is obstructed.
    const auto landing = glm::vec2(player_.position().x, spawn.y);
    const auto shape = collisionShape(nextRoom.playerMask, landing);
    if (std::ranges::none_of(nextRoom.obstacles, [&](auto box) { return overlaps(shape, box); })) spawn = landing;
  }
  const auto inventory = player_.inventory();
  const auto facing = player_.facing();
  if (room_.persistent) savedRooms_.insert_or_assign(path_, player_.state());
  path_ = std::move(nextPath);
  room_ = std::move(nextRoom);
  auto saved = savedRooms_.extract(path_);
  player_ = WalkSession(room_, spawn, saved.empty() ? std::nullopt : std::optional(std::move(saved.mapped())), inventory, facing);
  if (leaving_) player_.startTrain();
  retry_ = player_;
}

void WalkRun::setTrial(WalkSession session) {
  player_ = std::move(session);
  retry_ = player_;
  fade_ = 0;
  leaving_ = false;
}

void WalkRun::startStairTrial() {
  if (!room_.stairs || room_.stairs->direction.y != -1) return;
  const auto& stairs = *room_.stairs;
  const auto spawn = stairs.arrow.position + glm::vec2(0, 44);
  WalkSession placement(room_, spawn);
  auto state = placement.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  auto& target = state.enemies.front();
  const glm::vec2 guard{spawn.x + 21, stairs.trigger.bottom - room_.playerMask.top};
  target = spawnEnemy({EnemyKind::Stationary, guard, 0}, state.random);
  target.weapon = WeaponKind::Club;
  target.ammo = 7;
  target.checkDelay = 36'000;
  setTrial(WalkSession(room_, spawn, std::move(state), {WeaponKind::Bat, 12}));

  // Stage an empty lower floor so the same stair rules can be tested in both directions.
  const auto lower = loadWalkRoom(stairs.destination);
  WalkSession lowerTrial(lower, lower.spawn);
  auto cleared = lowerTrial.state();
  for (auto& enemy : cleared.enemies) enemy.active = false;
  savedRooms_.insert_or_assign(stairs.destination, std::move(cleared));
  multiRoomTrial_ = true;
}

bool WalkRun::startBriefcaseTrial() {
  if (!room_.stairs) return false;
  const bool fromEntrance = room_.stairs->direction.y < 0;
  if (fromEntrance) {
    auto lowerPath = room_.stairs->destination;
    room_ = loadWalkRoom(lowerPath);
    path_ = std::move(lowerPath);
  }
  const auto& stairs = *room_.stairs;
  const auto spawn = stairs.arrow.position + glm::vec2(0, -60);
  WalkSession initial(room_, spawn);
  auto state = initial.state();
  auto carrier = std::ranges::find(state.enemies, EnemyKind::Briefcase, &EnemyState::kind);
  if (carrier == state.enemies.end()) throw std::runtime_error("Briefcase trial requires the Metro carrier");
  for (auto& enemy : state.enemies) enemy.active = false;
  *carrier = spawnEnemy({EnemyKind::Briefcase, spawn + glm::vec2(0, 24), 270}, state.random);
  setTrial(WalkSession(room_, spawn, std::move(state), {WeaponKind::Bat, 12}, 270));

  const auto entrance = loadWalkRoom(stairs.destination);
  auto cleared = WalkSession(entrance, entrance.spawn).state();
  for (auto& enemy : cleared.enemies) enemy.active = false;
  savedRooms_.clear();
  savedRooms_.emplace(stairs.destination, std::move(cleared));
  multiRoomTrial_ = true;
  return fromEntrance;
}

void WalkRun::startTrainTrial() {
  if (!room_.train) return;
  const glm::vec2 platform{176, 288};
  auto cleared = WalkSession(room_, platform).state();
  for (auto& enemy : cleared.enemies) enemy.active = false;
  WalkSession trial(room_, platform, std::move(cleared), {.briefcase = true}, 180);
  trial.startTrain();
  setTrial(std::move(trial));
  multiRoomTrial_ = true;
}

void WalkRun::resetRoom() {
  const bool carriedFromAnotherRoom = !multiRoomTrial_ && !room_.briefcaseArt && player_.inventory().briefcase;
  if (multiRoomTrial_) savedRooms_.clear();
  multiRoomTrial_ = false;
  setTrial(WalkSession(room_, room_.spawn, std::nullopt, {.briefcase = carriedFromAnotherRoom}));
}

void WalkRun::retry() {
  player_ = retry_;
  fade_ = 0;
  leaving_ = false;
}

}
