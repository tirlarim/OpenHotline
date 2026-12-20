#include "Subway.hpp"

#include "Enemy.hpp"
#include "EnemyRules.hpp"
#include "Mission.hpp"
#include "Player.hpp"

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

xyz::polymorphic<Scene> SubwayArt::start() const {
  return xyz::polymorphic<Scene>(std::in_place_type<SubwayScene>, std::static_pointer_cast<const SubwayArt>(shared_from_this()));
}

void SubwayArt::depths(std::vector<i32>& depths) const {
  depths.push_back(draw.depth);
  depths.push_back(frames.front().depth);
}

Turn SubwayScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Arrival && world.player.inventory.briefcase && !train) train.emplace();
  if (stage == SceneStage::Surroundings) ride(world);
  if (stage == SceneStage::Opponents) unload(world);
  return Turn::Open;
}

void SubwayScene::hold(SceneHold& hold, const SceneFacts&) const {
  if (!train || !train->controlsLocked()) return;
  hold.locked = hold.keepsFacing = true;
  hold.subject = art_->draw.position;
}

void SubwayScene::report(Progress& progress, const WalkRoomState&) const {
  if (!train) return;
  progress.stageClear = progress.objectiveDone = progress.carReady = train->cleared;
  progress.stairsOpen = false;
}

void SubwayScene::reshape(RoomShape& shape) const {
  if (train && !train->solid) shape.opened.push_back(art_->bounds);
}

void SubwayScene::ride(const SceneWorld& world) {
  if (!train || train->ticks == closedStep) return;
  ++train->ticks;
  if (train->ticks == doorAlarm) world.state.sounds.push_back(Sound::SubwayDoor);
  if (train->ticks != spawnStep) return;
  train->solid = false;
  world.room.updateGeometry(world.state);
  for (const auto& door : art_->doors) {
    if (!door.opens) continue;
    const auto spawn = door.position - glm::vec2(20, 0);
    world.state.enemies.push_back(spawnEnemy({EnemyKind::Mobile, spawn, 0}, world.state.random));
  }
}

void SubwayScene::unload(const SceneWorld& world) {
  if (!train || !train->enemiesSpawned()) return;
  // objTrain becomes solid again as soon as no living enemy overlaps its body. A knocked-out fighter counts:
  // GMX pushes objKnockedOut out of solids, but here it would be sealed inside and the wave could never end.
  if (!train->solid) {
    train->solid = std::ranges::none_of(world.state.enemies, [&](const EnemyState& enemy) {
      if (!enemy.active || enemy.corpse || enemy.kind == EnemyKind::Briefcase) return false;
      const auto& art = world.room.enemyAssets.art(enemy.sprite());
      return overlaps(collisionShape(art.mask, enemy.position, enemy.direction, {1, enemy.scaleY}),
                      art_->bounds);
    });
    if (train->solid) world.room.updateGeometry(world.state);
  }
  if (train->doorsClosing() && remainingEnemies(world.state) == 0) train->cleared = true;
}

void SubwayScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts&) const {
  if (!train) return;
  draws.push_back(art_->draw);
  for (const auto& door : art_->doors) {
    auto pose = art_->frames[door.opens ? train->doorFrame() : 0];
    pose.position = door.position;
    draws.push_back(std::move(pose));
  }
}

}
