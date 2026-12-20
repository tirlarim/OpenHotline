#include "WalkSession.hpp"

#include <algorithm>

namespace oh {
namespace {

// objTrain alarms lock the bag carrier for 100 steps, starting at step 40.
// objSubwayDoor receives its alarm at 90, waits 100 steps from first visibility,
// opens 12 frames at 0.5 per step, then spawns on the following step.
constexpr i32 lockStep = 40;
constexpr i32 unlockStep = lockStep + 100;
constexpr i32 doorAlarm = 90;
constexpr i32 doorWait = 100;
constexpr i32 openingDelay = std::max(doorAlarm, doorWait);
constexpr i32 animationSteps = 24;
constexpr i32 spawnStep = openingDelay + animationSteps + 1;
constexpr i32 closingStep = spawnStep + 100;
constexpr i32 closedStep = closingStep + animationSteps - 1;

}

bool SubwayTrainState::controlsLocked() const {
  return ticks >= lockStep && ticks < unlockStep;
}

bool SubwayTrainState::enemiesSpawned() const {
  return ticks >= spawnStep;
}

bool SubwayTrainState::doorsClosing() const {
  return ticks >= closingStep;
}

usize SubwayTrainState::doorFrame() const {
  const i32 amount = doorsClosing() ? closedStep - ticks : ticks - openingDelay;
  return static_cast<usize>(std::clamp(amount, 0, animationSteps) / 2);
}

void WalkSession::trainHolds(SceneHold& hold) const {
  if (!state_.train || !state_.train->controlsLocked()) return;
  hold.locked = hold.keepsFacing = true;
  hold.subject = room_->train->draw.position;
}

void WalkSession::startTrain() {
  if (room_->train && player_.inventory.briefcase && !state_.train) state_.train.emplace();
}

void WalkSession::stepTrain() {
  if (!state_.train || state_.train->ticks == closedStep) return;
  auto& train = *state_.train;
  ++train.ticks;
  if (train.ticks == doorAlarm) state_.sounds.push_back(Sound::SubwayDoor);
  if (train.ticks != spawnStep) return;
  train.solid = false;
  for (const auto& door : room_->train->doors) {
    if (!door.opens) continue;
    const auto spawn = door.position - glm::vec2(20, 0);
    state_.enemies.push_back(spawnEnemy({EnemyKind::Mobile, spawn, 0}, state_.random));
  }
}

void WalkSession::updateTrain() {
  if (!state_.train || !state_.train->enemiesSpawned()) return;
  auto& train = *state_.train;
  // objTrain becomes solid again as soon as no living enemy overlaps its body. A knocked-out fighter counts:
  // GMX pushes objKnockedOut out of solids, but here it would be sealed inside and the wave could never end.
  if (!train.solid) {
    train.solid = std::ranges::none_of(state_.enemies, [&](const EnemyState& enemy) {
      if (!enemy.active || enemy.corpse || enemy.kind == EnemyKind::Briefcase) return false;
      const auto& art = room_->enemyAssets.art(enemy.sprite());
      return overlaps(collisionShape(art.mask, enemy.position, enemy.direction, {1, enemy.scaleY}),
                      room_->train->bounds);
    });
  }
  if (train.doorsClosing() && remainingEnemies() == 0) train.cleared = true;
}

void WalkSession::appendTrainDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.train) return;
  const auto& train = *room_->train;
  draws.push_back(train.draw);
  for (const auto& door : train.doors) {
    auto pose = train.frames[door.opens ? state_.train->doorFrame() : 0];
    pose.position = door.position;
    draws.push_back(std::move(pose));
  }
}

}
