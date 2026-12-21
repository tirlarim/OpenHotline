#include "Mission.hpp"
#include "RoomSession.hpp"
#include <algorithm>

// When a stage, a mission and its objective are done.
namespace oh {

usize remainingEnemies(const RoomState& state) {
  // objTransitioner counts idle and knocked-out enemies, including objESubwayStatic.
  return static_cast<usize>(std::ranges::count_if(state.enemies, [](const EnemyState& enemy) {
    return enemy.active && !enemy.corpse;
  }));
}

Progress progressOf(const RoomState& state) {
  Progress progress;
  for (const auto& scene : state.scenes) scene->report(progress, state);
  return progress;
}

bool missionDone(const RoomState& state) { return state.missionDone || progressOf(state).missionDone; }

bool stairsOpen(const Room& room, const RoomState& state) {
  if (room.stairs.empty()) return false;
  if (const auto open = progressOf(state).stairsOpen) return *open;
  // objTransitioner waits only for the carrier of the briefcase and says GO while his case still lies on the floor. But
  // nothing happens upstairs without it, so the stairs stay shut until the player has taken it.
  return remainingEnemies(state) == 0 && !state.briefcase;
}

// These stairs stop the player and the briefcase like walls until everybody is dead.
std::span<const Stairway> blockedStairs(const Room& room, const RoomState& state) {
  return stairsOpen(room, state) ? std::span<const Stairway>{} : room.stairs;
}

bool carReady(const Room& room, const RoomState& state, const PlayerInventory& inventory, bool talks) {
  if (!room.car || room.car->destination.empty()) return false;
  const auto progress = progressOf(state);
  if (progress.hearsOut && talks) return false;
  if (progress.carReady) return *progress.carReady;
  return (inHomeHall(room.id) && inventory.order) ||
         (inEntrance(room.id) && missionDone(state)) || inShop(room.id);
}

bool RoomSession::stageClear() const {
  // A dead player has not won, even if his last throw still kills somebody. scrCheckMissionComplete waits for objPlayer.
  if (state_.story || dead()) return false;
  if (const auto clear = progressOf(state_).stageClear) return *clear;
  // On the lower floor of a building this tells the player that the stairs are open. They can be out of sight.
  if (inBuilding(room_->id)) {
    return remainingEnemies() == 0 && std::ranges::none_of(state_.bullets, &Bullet::hostile);
  }
  // The lower floor is clear only after the briefcase is taken, which shows its own banner.
  if (room_->id != RoomId::StationEntrance) return true;
  return remainingEnemies() == 0 && !std::ranges::contains(state_.enemies, std::optional(EnemySprite::Crawl), &EnemyState::corpse);
}

bool RoomSession::objectiveDone() const {
  if (state_.story) return false;
  if (const auto done = progressOf(state_).objectiveDone) return *done;
  if (inBuilding(room_->id)) return missionDone();
  return player_.inventory.briefcase;
}

bool RoomSession::floorDone() const {
  return missionDone() || (onUpperFloor(room_->id) && remainingEnemies() == 0);
}

Fallen RoomSession::fallen() const {
  return {player_.position, player_.death ? player_.death->direction : 0, player_.death ? player_.death->scaleY : 1};
}

f32 RoomSession::musicVolume() const {
  f32 volume = 1;
  for (const auto& scene : state_.scenes) volume = std::min(volume, scene->musicVolume());
  return volume;
}

void completeMission(RoomState& state, Hud& hud) {
  state.missionDone = true;
  state.sounds.push_back(Sound::MissionClear);
  hud.showChapterClear();
}

void RoomSession::stepOutcome() {
  const bool clear = stageClear();
  if (clear && !wasClear_ && !state_.missionDone) {
    using Banner = Progress::Banner;
    auto banner = progressOf(state_).banner.value_or(Banner::Stage);
    if (onUpperFloor(room_->id) || onOnlyFloor(room_->id)) banner = Banner::Mission;
    if (banner == Banner::Mission) completeMission();
    if (banner == Banner::Chapter) hud_.showChapterClear();
    if (banner == Banner::Stage) hud_.showStageClear();
  }
  wasClear_ = clear;
}

}
