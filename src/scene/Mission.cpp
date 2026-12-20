#include "Mission.hpp"

#include "WalkSession.hpp"

#include <algorithm>

// When a stage, a mission and its objective are done.
namespace oh {

usize remainingEnemies(const WalkRoomState& state) {
  // objTransitioner counts idle and knocked-out enemies, including objESubwayStatic.
  return static_cast<usize>(std::ranges::count_if(state.enemies, [](const EnemyState& enemy) {
    return enemy.active && !enemy.corpse;
  }));
}

bool alleyCleared(const WalkRoomState& state) { return state.alley && remainingEnemies(state) == 0; }

bool carriesGirl(const WalkRoomState& state) { return state.producer && state.producer->girl == GirlPhase::Carried; }

bool missionDone(const WalkRoomState& state) { return state.missionDone || alleyCleared(state); }

bool stairsOpen(const WalkRoom& room, const WalkRoomState& state) {
  // The police drive the player out of the den, whoever is left there. In the source the stairs also open when everybody
  // is dead before the police come. Then the player stood in front of a closed car and did not know why.
  if (room.id == RoomId::DenFloor) return !state.raid->officers.empty();
  return !room.stairs.empty() && !state.train && !state.producer && (!state.owner || state.owner->phase == ClubOwnerPhase::Dead) && remainingEnemies(state) == 0;
}

// These stairs stop the player and the briefcase like walls until everybody is dead.
std::span<const Stairway> blockedStairs(const WalkRoom& room, const WalkRoomState& state) {
  return stairsOpen(room, state) ? std::span<const Stairway>{} : room.stairs;
}

bool carReady(const WalkRoom& room, const WalkRoomState& state, const PlayerInventory& inventory, bool talks) {
  // The player hears the two men at the pentagram to the end, and their picture leaves the view. In the source he can drive
  // away below the banner.
  if (state.ritual && (!state.ritual->over() || talks)) return false;
  return room.car && !room.car->destination.empty() &&
         ((state.train && state.train->cleared) || alleyCleared(state) || (inHomeHall(room.id) && inventory.order) ||
          (inEntrance(room.id) && (room.producer ? carriesGirl(state) : missionDone(state))) || inShop(room.id));
}

bool WalkSession::stageClear() const {
  // A dead player has not won, even if his last throw still kills somebody. scrCheckMissionComplete waits for objPlayer.
  if (state_.story || dead()) return false;
  if (state_.train) return state_.train->cleared;
  if (state_.alley) return alleyCleared();
  // The end of the last fight has a banner of its own.
  if (state_.hall || state_.balcony) return false;
  // On the lower floor of a building this tells the player that the stairs are open. They can be out of sight.
  if (state_.prison && !state_.prison->filesTaken) return false;
  if (inBuilding(room_->id)) {
    return remainingEnemies() == 0 && std::ranges::none_of(state_.bullets, &Bullet::hostile);
  }
  // The lower floor is clear only after the briefcase is taken, which shows its own banner.
  if (room_->id != RoomId::StationEntrance) return true;
  return remainingEnemies() == 0 && !std::ranges::contains(state_.enemies, std::optional(EnemySprite::Crawl), &EnemyState::corpse);
}

bool WalkSession::objectiveDone() const {
  if (state_.story) return false;
  if (room_->dumpster) return alleyCleared();
  if (room_->producer) return carriesGirl();
  if (inBuilding(room_->id)) return missionDone();
  return state_.train ? state_.train->cleared : player_.inventory.briefcase;
}

void WalkSession::completeMission() {
  finishMission();
  state_.sounds.push_back(Sound::MissionClear);
  hud_.showChapterClear();
}

void WalkSession::stepOutcome() {
  const bool clear = stageClear();
  // Nobody counts any more when the mission is done, also when the van comes after that.
  if (clear && !wasClear_ && !state_.missionDone && !state_.van) {
    if (onUpperFloor(room_->id) || onOnlyFloor(room_->id) || state_.prison) completeMission();
    else if (room_->dumpster) hud_.showChapterClear();
    // The way into the office opens without a word.
    else if (!state_.owner) hud_.showStageClear();
  }
  wasClear_ = clear;
}

}
