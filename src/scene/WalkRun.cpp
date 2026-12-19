#include "WalkRun.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace openhotline {

WalkRun::WalkRun(std::filesystem::path path, MetroProgress progress)
    : missionPath_(std::move(path)), path_(missionPath_), room_(loadWalkRoom(path_)),
      player_(room_, room_.spawn, std::nullopt, room_.spawnInventory), retry_(player_), progress_(progress) {}

bool WalkRun::step(const WalkInput& input) {
  if (results_) {
    stepResults(input);
    return false;
  }
  if (!player_.dead()) ++elapsedSteps_;
  // objEffector decreases amount by 10 on exit and restores it by 5 on entry.
  if (leaving_ || player_.car().phase == CarPhase::Departing) {
    if (leaving_) player_.stepStairs();
    else player_.step({});
    fade_ = std::min(fadeLimit, fade_ + 10);
    if (fade_ < fadeLimit) return false;
    const auto& destination = leaving_ ? room_.stairs->destination : room_.car->destination;
    if (destination.filename() == "rmScore.room.gmx") {
      showResults(destination, player_.score().summary(elapsedSteps_), trial_ ? std::optional(progress_) : std::nullopt);
    } else {
      travel(destination);
    }
    leaving_ = false;
    return true;
  }

  fade_ = std::max(0, fade_ - 5);
  const bool depositing = player_.depositingBriefcase();
  player_.step(input);
  // objHobo replaces the alley-entry checkpoint once the encounter begins.
  if (depositing && !player_.depositingBriefcase()) {
    retry_ = player_;
    retrySteps_ = elapsedSteps_;
  }
  if (fade_ == 0 && player_.stairsContact()) leaving_ = true;
  return false;
}

void WalkRun::showResults(const std::filesystem::path& path, MissionResults summary, std::optional<MetroProgress> preview) {
  results_.emplace(std::move(summary), preview.value_or(progress_), preview.has_value(),
                   loadResultsArt(path.parent_path()));
  resultsLeaving_ = false;
}

void WalkRun::stepResults(const WalkInput& input) {
  if (resultsLeaving_) {
    results_->step(false, false);
    fade_ = std::min(fadeLimit, fade_ + 5);
    if (fade_ == fadeLimit) {
      results_->nextPage();
      resultsLeaving_ = false;
      if (results_->page() == ResultsPage::Complete && !results_->preview()) progress_ = results_->progress();
    }
    return;
  }
  fade_ = std::max(0, fade_ - 10);
  const bool pressed = input.attackPressed || input.executePressed;
  resultsLeaving_ = results_->step(input.attackHeld, pressed && fade_ == 0);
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
  const auto inventory = leaving_ ? player_.inventory() : nextRoom.spawnInventory;
  const auto facing = leaving_ ? player_.facing() : 0;
  if (leaving_ && room_.persistent) savedRooms_.insert_or_assign(path_, player_.state());
  if (!leaving_) savedRooms_.clear(); // objPlayerCarEnter leaves a non-persistent floor behind.
  path_ = std::move(nextPath);
  room_ = std::move(nextRoom);
  auto saved = savedRooms_.extract(path_);
  player_ = WalkSession(room_, spawn, saved.empty() ? std::nullopt : std::optional(std::move(saved.mapped())),
                        inventory, facing, player_.score());
  if (leaving_) player_.startTrain();
  retry_ = player_;
  retrySteps_ = elapsedSteps_;
}

void WalkRun::setTrial(WalkSession session) {
  player_ = std::move(session);
  retry_ = player_;
  retrySteps_ = elapsedSteps_;
  results_.reset();
  fade_ = 0;
  leaving_ = false;
  trial_ = true;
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

void WalkRun::startCarTrial() {
  if (!room_.train || !room_.car || room_.car->destination.empty()) return;
  startTrainTrial();
  while (!player_.state().train->enemiesSpawned()) player_.step({});
  auto state = player_.state();
  for (auto& enemy : state.enemies) {
    if (!enemy.active) continue;
    enemy.corpse = EnemySprite::BackBlunt;
    enemy.speed = 0;
    enemy.frame = 4;
  }

  const auto approach = room_.car->frames.front().position - glm::vec2(0, 48);
  WalkSession trial(room_, approach, std::move(state), {.briefcase = true}, 270);
  while (!trial.carReady()) trial.step({});
  setTrial(std::move(trial));
}

void WalkRun::startAlleyTrial() {
  if (!room_.dumpster) return;
  const auto approach = room_.dumpster->frames.front().position + glm::vec2(32, 57);
  elapsedSteps_ = 0;
  setTrial(WalkSession(room_, approach, std::nullopt, {.briefcase = true}, 90));
}

void WalkRun::startAlleyDepartureTrial() {
  if (!room_.dumpster || !room_.car) return;
  const auto& car = *room_.car;
  const auto approach = car.frames.front().position - car.boardingDirection * 96.0F;
  auto state = WalkSession(room_, approach).state();
  state.alley = AlleyEncounter{15};
  auto hobo = spawnEnemy({EnemyKind::Hobo, {52, 304}, std::nullopt}, state.random);
  MissionScore score;
  finishEnemy(hobo, {.weapon = WeaponKind::Bat}, state, score);
  state.enemies.push_back(std::move(hobo));
  elapsedSteps_ = 0;
  setTrial(WalkSession(room_, approach, std::move(state), {}, 90, std::move(score)));
}

void WalkRun::startScoreTrial(bool unlocks) {
  MissionScore score;
  score.pickUp(WeaponKind::Bat);
  score.pickUp(WeaponKind::Knife);
  score.pickUp(WeaponKind::Bat);
  score.record(CombatAward::MeleeKillArmedEnemy, {100, 100}, 2);
  score.record(CombatAward::PunchKnockout, {130, 100}, 1);
  score.record(CombatAward::DoorSlam, {150, 100}, 1);
  score.record(CombatAward::ThrowKnockout, {170, 100}, 1);
  score.record(CombatAward::WeaponExecution, {220, 100}, 1);
  for (int tick = 0; tick < 121; ++tick) score.advanceCombo();
  const MetroProgress preview = unlocks ? MetroProgress{.totalScore = 45'000, .highScore = 16'200,
                                                       .bestGrade = 8, .metroCleared = true} : MetroProgress{};
  showResults(path_.parent_path() / "rmScore.room.gmx", score.summary(1'200), preview);
  fade_ = 0;
}

void WalkRun::startRecordingTrial() {
  // The reference recording settles on 23,417 points and shows 78 seconds on the details page.
  MissionResults score{{12, 3'400}, 4'690, 3'180, 4'300, 1'500, 4'382, 0,
                       {"Door Slam", "Exposure", "4x combo", "Exposure", "2x combo", "Execution", "Execution"}};
  const MetroProgress preview{.weapons = 1, .metroCleared = true, .rasmus = true};
  showResults(path_.parent_path() / "rmScore.room.gmx", std::move(score), preview);
  fade_ = fadeLimit;
}

void WalkRun::resetRoom() {
  if (path_ == missionPath_) {
    restartMission();
    return;
  }
  const bool carriedFromAnotherRoom = !multiRoomTrial_ && !room_.briefcaseArt && player_.inventory().briefcase;
  if (multiRoomTrial_) savedRooms_.clear();
  multiRoomTrial_ = false;
  auto inventory = room_.spawnInventory;
  inventory.briefcase |= carriedFromAnotherRoom;
  elapsedSteps_ = 0;
  // The clock and the score restart in the middle of the mission, so the results stay a preview.
  setTrial(WalkSession(room_, room_.spawn, std::nullopt, inventory));
}

void WalkRun::restartMission() {
  if (path_ != missionPath_) {
    room_ = loadWalkRoom(missionPath_);
    path_ = missionPath_;
  }
  savedRooms_.clear();
  multiRoomTrial_ = false;
  elapsedSteps_ = 0;
  setTrial(WalkSession(room_, room_.spawn, std::nullopt, room_.spawnInventory));
  trial_ = false;
}

void WalkRun::retry() {
  if (results_ && results_->page() == ResultsPage::Complete && !results_->preview()) {
    restartMission();
    return;
  }
  player_ = retry_;
  elapsedSteps_ = retrySteps_;
  results_.reset();
  fade_ = 0;
  leaving_ = false;
}

}
