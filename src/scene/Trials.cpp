#include "Trials.hpp"

#include "Alley.hpp"
#include "Angles.hpp"
#include "Mansion.hpp"
#include "Subway.hpp"
#include "errors/RuntimeError.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <utility>

namespace oh {

// Sets up runs from the inside, so WalkRun does not need a public setter for each trial.
class WalkTrials {
public:
  static bool start(WalkRun& run, RunTrial trial);

private:
  static void stair(WalkRun& run);
  static bool briefcase(WalkRun& run);
  static void train(WalkRun& run);
  static void car(WalkRun& run);
  static void alley(WalkRun& run);
  static void alleyDeparture(WalkRun& run);
  static void score(WalkRun& run, bool unlocks);
  static void recording(WalkRun& run);
  static bool mansion(WalkRun& run, RunTrial trial);
};

bool startTrial(WalkRun& run, RunTrial trial) {
  return WalkTrials::start(run, trial);
}

bool WalkTrials::start(WalkRun& run, RunTrial trial) {
  switch (trial) {
    case RunTrial::Stairs: stair(run); return false;
    case RunTrial::Briefcase: return briefcase(run);
    case RunTrial::Train: train(run); return false;
    case RunTrial::Car: car(run); return false;
    case RunTrial::Alley: alley(run); return false;
    case RunTrial::AlleyDeparture: alleyDeparture(run); return false;
    case RunTrial::Score: score(run, false); return true;
    case RunTrial::Unlock: score(run, true); return true;
    case RunTrial::Recording: recording(run); return true;
    case RunTrial::Bodyguard:
    case RunTrial::LastBoss:
    case RunTrial::OldMan: return mansion(run, trial);
  }
  return false;
}

void WalkTrials::stair(WalkRun& run) {
  if (run.room_.stairs.empty() || run.room_.stairs.front().direction.y != -1) return;
  const auto& stairs = run.room_.stairs.front();
  const auto spawn = stairs.arrow.position + glm::vec2(0, 44);
  WalkSession placement(run.room_, spawn);
  auto state = placement.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  auto& target = state.enemies.front();
  const glm::vec2 guard{spawn.x + 21, stairs.trigger.bottom - run.room_.playerMask.top};
  target = spawnEnemy({EnemyKind::Stationary, guard, 0}, state.random);
  target.weapon = WeaponKind::Club;
  target.ammo = 7;
  target.checkDelay = 36'000;
  run.setTrial(WalkSession(run.room_, spawn, std::move(state), {WeaponKind::Bat, 12}));

  // Stage an empty lower floor so the same stair rules can be tested in both directions.
  const auto lower = loadWalkRoom(stairs.destination);
  WalkSession lowerTrial(lower, lower.spawn);
  auto cleared = lowerTrial.state();
  for (auto& enemy : cleared.enemies) enemy.active = false;
  run.savedRooms_.insert_or_assign(stairs.destination, std::move(cleared));
  run.multiRoomTrial_ = true;
}

bool WalkTrials::briefcase(WalkRun& run) {
  if (run.room_.stairs.empty()) return false;
  const bool fromEntrance = run.room_.stairs.front().direction.y < 0;
  if (fromEntrance) {
    auto lowerPath = run.room_.stairs.front().destination;
    run.room_ = loadWalkRoom(lowerPath);
    run.path_ = std::move(lowerPath);
  }
  const auto& stairs = run.room_.stairs.front();
  const auto spawn = stairs.arrow.position + glm::vec2(0, -60);
  WalkSession initial(run.room_, spawn);
  auto state = initial.state();
  auto carrier = std::ranges::find(state.enemies, EnemyKind::Briefcase, &EnemyState::kind);
  if (carrier == state.enemies.end()) throw RuntimeError("Briefcase trial requires the Metro carrier");
  for (auto& enemy : state.enemies) enemy.active = false;
  *carrier = spawnEnemy({EnemyKind::Briefcase, spawn + glm::vec2(0, 24), 270}, state.random);
  run.setTrial(WalkSession(run.room_, spawn, std::move(state), {WeaponKind::Bat, 12}, 270));

  const auto entrance = loadWalkRoom(stairs.destination);
  auto cleared = WalkSession(entrance, entrance.spawn).state();
  for (auto& enemy : cleared.enemies) enemy.active = false;
  run.savedRooms_.clear();
  run.savedRooms_.emplace(stairs.destination, std::move(cleared));
  run.multiRoomTrial_ = true;
  return fromEntrance;
}

void WalkTrials::train(WalkRun& run) {
  if (!findArt<SubwayArt>(run.room_.scenes)) return;
  const glm::vec2 platform{176, 288};
  auto cleared = WalkSession(run.room_, platform).state();
  for (auto& enemy : cleared.enemies) enemy.active = false;
  WalkSession trial(run.room_, platform, std::move(cleared), {.briefcase = true}, 180);
  trial.arrive();
  run.setTrial(std::move(trial));
  run.multiRoomTrial_ = true;
}

void WalkTrials::car(WalkRun& run) {
  if (!findArt<SubwayArt>(run.room_.scenes) || !run.room_.car || run.room_.car->destination.empty()) return;
  train(run);
  while (!findScene<SubwayScene>(run.player_.state().scenes)->train->enemiesSpawned()) run.player_.step({});
  auto state = run.player_.state();
  for (auto& enemy : state.enemies) {
    if (!enemy.active) continue;
    enemy.corpse = EnemySprite::BackBlunt;
    enemy.speed = 0;
    enemy.frame = 4;
  }

  const auto approach = run.room_.car->frames.front().position - glm::vec2(0, 48);
  WalkSession trial(run.room_, approach, std::move(state), {.briefcase = true}, 270);
  while (!trial.carReady()) trial.step({});
  run.setTrial(std::move(trial));
}

void WalkTrials::alley(WalkRun& run) {
  if (!findArt<AlleyArt>(run.room_.scenes)) return;
  const auto approach = findArt<AlleyArt>(run.room_.scenes)->frames.front().position + glm::vec2(32, 57);
  run.elapsedSteps_ = 0;
  run.setTrial(WalkSession(run.room_, approach, std::nullopt, {.briefcase = true}, 90));
}

void WalkTrials::alleyDeparture(WalkRun& run) {
  if (!findArt<AlleyArt>(run.room_.scenes) || !run.room_.car) return;
  const auto& car = *run.room_.car;
  const auto approach = car.frames.front().position - car.boardingDirection * 96.0F;
  auto state = WalkSession(run.room_, approach).state();
  findScene<AlleyScene>(state.scenes)->encounter = AlleyEncounter{15};
  auto hobo = spawnEnemy({EnemyKind::Hobo, {52, 304}, std::nullopt}, state.random);
  MissionScore score;
  finishEnemy(hobo, {.weapon = WeaponKind::Bat}, state, score);
  state.enemies.push_back(std::move(hobo));
  run.elapsedSteps_ = 0;
  run.setTrial(WalkSession(run.room_, approach, std::move(state), {}, 90, std::move(score)));
}

void WalkTrials::score(WalkRun& run, bool unlocks) {
  MissionScore score;
  score.pickUp(WeaponKind::Bat);
  score.pickUp(WeaponKind::Knife);
  score.pickUp(WeaponKind::Bat);
  score.record(CombatAward::MeleeKillArmedEnemy, {100, 100}, 2);
  score.record(CombatAward::PunchKnockout, {130, 100}, 1);
  score.record(CombatAward::DoorSlam, {150, 100}, 1);
  score.record(CombatAward::ThrowKnockout, {170, 100}, 1);
  score.record(CombatAward::WeaponExecution, {220, 100}, 1);
  for (i32 tick = 0; tick < 121; ++tick) score.advanceCombo();
  const GameProgress preview = unlocks ? GameProgress{.totalScore = 45'000, .chapters = {{{16'200, 8, true}}}} : GameProgress{};
  run.showResults(roomPath(run.path_.parent_path(), RoomId::Score), score.summary(1'200), preview);
  run.fade_ = 0;
  run.cutView();
}

void WalkTrials::recording(WalkRun& run) {
  // The reference recording settles on 23,417 points and shows 78 seconds on the details page.
  MissionResults score{{12, 3'400}, 4'690, 3'180, 4'300, 1'500, 4'382, 0,
                       {{Feat::Kind::DoorSlam}, {Feat::Kind::Exposure}, {Feat::Kind::Combo, 4}, {Feat::Kind::Exposure}, {Feat::Kind::Combo, 2},
                        {Feat::Kind::Execution}, {Feat::Kind::Execution}}};
  const GameProgress preview{.weapons = 1, .chapters = {{{.cleared = true}}}, .masks = 0b11};
  run.showResults(roomPath(run.path_.parent_path(), RoomId::Score), std::move(score), preview);
  run.fade_ = WalkRun::fadeLimit;
  run.cutView();
}

// The fights in the hall and the last scene are far from any start.
bool WalkTrials::mansion(WalkRun& run, RunTrial trial) {
  if (chapterOf(run.room_.id) != Chapter::Showdown) return false;
  const bool upstairs = trial == RunTrial::OldMan;
  const auto path = roomPath(run.path_.parent_path(), upstairs ? RoomId::MansionBalcony : RoomId::MansionHall);
  const bool moves = path != run.path_;
  if (moves) {
    run.room_ = loadWalkRoom(path);
    run.path_ = path;
    run.savedRooms_.clear();
  }
  const auto place = upstairs ? glm::vec2(144, 250) : glm::vec2(224, 300);
  auto state = WalkSession(run.room_, place).state();
  PlayerInventory inventory{.lastGun = upstairs};
  if (!upstairs) {
    const auto barred = [&](usize door) { return run.room_.doors[door].horizontal; };
    for (usize door = 0; door < state.doors.size(); ++door) state.doors[door].barred = barred(door);
    auto& hall = findScene<HallScene>(state.scenes)->hall;
    for (auto& panther : hall.panthers) panther.pose = PantherPose::Dead;
    state.weapons.clear();
    hall.phase = HallPhase::Panthers;
    if (trial == RunTrial::Bodyguard) {
      inventory.weapon = WeaponKind::Trophy;
    } else {
      // The boss speaks, and three knives lie around his dead bodyguard.
      hall.guard.position = hall.guard.previous = {224, 340};
      hall.phase = HallPhase::Impressed;
      for (const auto offset : {glm::vec2(-24, 10), glm::vec2(20, -16), glm::vec2(8, 26)}) {
        state.weapons.push_back({WeaponKind::ThrowingKnife, hall.guard.position + offset, 0, 0, offset.x * 5, 1, 1, 0, false, -1});
      }
    }
    run.room_.updateGeometry(state);
  }
  run.elapsedSteps_ = 0;
  run.setTrial(WalkSession(run.room_, place, std::move(state), inventory, 90));
  return moves;
}

WalkSession makeDoorTrial(const WalkRoom& room, usize doorIndex, DoorTrial trial) {
  const auto& door = room.doors.at(doorIndex);
  if (door.solid || room.enemies.empty()) throw RuntimeError("The door trial needs an unlocked door and an enemy");
  const auto along = door.horizontal ? glm::vec2(door.mirrored ? -1 : 1, 0) : glm::vec2(0, door.mirrored ? -1 : 1);
  const auto playerSide = door.horizontal ? glm::vec2(0, 1) : glm::vec2(-1, 0);
  const auto center = door.draw.position + along * 16.0F;
  const auto enemyPosition = center - playerSide * 18.0F;
  const auto playerPosition = center + playerSide * (trial == DoorTrial::EnemyPush ? 48.0F : 26.0F);
  WalkSession initial(room, playerPosition);
  auto state = initial.state();
  const auto nearest = std::ranges::min_element(state.enemies, {}, [&](const EnemyState& enemy) {
    return glm::distance(enemy.position, center);
  });
  for (auto& enemy : state.enemies) enemy.active = false;
  const auto kind = trial == DoorTrial::EnemyPush ? EnemyKind::Mobile : EnemyKind::Stationary;
  const auto direction = door.horizontal ? 270.0F : 180.0F;
  *nearest = spawnEnemy({kind, enemyPosition, direction}, state.random);
  nearest->weapon = WeaponKind::Club;
  nearest->checkDelay = 30;
  return WalkSession(room, playerPosition, std::move(state));
}

WalkSession makeAiTrial(const WalkRoom& room, AiTrial trial) {
  const bool downstairs = room.id == RoomId::StationDownstairs;
  const bool entrance = room.id == RoomId::StationEntrance;
  const bool available = (entrance && trial != AiTrial::LostTarget) ||
                         (downstairs && (trial == AiTrial::WallChase || trial == AiTrial::LostTarget));
  if (room.enemies.empty() || !available) {
    throw RuntimeError("The AI trial is unavailable in this room");
  }
  glm::vec2 enemyPosition{320, 260};
  glm::vec2 playerPosition{320, 295};
  glm::vec2 post = enemyPosition;
  if (trial == AiTrial::WallChase) {
    enemyPosition = downstairs ? glm::vec2(384, 224) : glm::vec2(232, 152);
    playerPosition = downstairs ? glm::vec2(384, 304) : glm::vec2(240, 240);
    post = enemyPosition;
  } else if (trial == AiTrial::ReturnToPost) {
    playerPosition = {320, 230};
    post = {320, 310};
  } else if (trial == AiTrial::LostTarget) {
    enemyPosition = {460, 144};
    playerPosition = {510, 144};
    post = {448, 112};
  }
  WalkSession initial(room, playerPosition);
  auto state = initial.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  auto& enemy = downstairs ? *std::ranges::min_element(state.enemies, {}, [&](const EnemyState& candidate) {
    return glm::distance(candidate.position, enemyPosition);
  }) : state.enemies.front();
  const auto delta = playerPosition - enemyPosition;
  const auto direction = directionOf(delta);
  enemy = spawnEnemy({EnemyKind::Stationary, enemyPosition, direction}, state.random);
  enemy.spawn = post;
  enemy.weapon = WeaponKind::Club;
  enemy.mode = EnemyMode::Charge;
  enemy.frame = 0;
  return WalkSession(room, playerPosition, std::move(state));
}

WalkSession makeCombatTrial(const WalkRoom& room, CombatTrial trial, WeaponKind weapon) {
  if (room.id != RoomId::StationEntrance) throw RuntimeError("Combat trials require the station entrance");
  const glm::vec2 player{300, 280};
  WalkSession initial(room, player);
  auto state = initial.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  PlayerInventory inventory{weapon, 0};
  if (trial == CombatTrial::Pickup) {
    state.weapons.push_back({weapon == WeaponKind::None ? WeaponKind::Bat : weapon, player + glm::vec2(20, 0),
                             0, 0, 0, 1, 1, 24});
    inventory = {};
  } else {
    const auto distance = trial == CombatTrial::Throw ? 76.0F : 24.0F;
    auto& enemy = state.enemies.front();
    enemy = spawnEnemy({EnemyKind::Stationary, player + glm::vec2(distance, 0), 0}, state.random);
    enemy.weapon = WeaponKind::Club;
    enemy.checkDelay = 600;
    if (trial == CombatTrial::Execution) {
      enemy.knockedOut = true;
      enemy.weapon = WeaponKind::None;
      enemy.recovery = 600;
      enemy.frame = 1;
    }
  }
  if (trial == CombatTrial::Throw && weapon == WeaponKind::None) inventory.weapon = WeaponKind::Bat;
  return WalkSession(room, player, std::move(state), inventory);
}

}
