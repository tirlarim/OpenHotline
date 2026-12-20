#pragma once

#include "WalkRoom.hpp"

#include <types/types.h>

#include <span>

namespace oh {

// What all scenes of the room say about it.
Progress progressOf(const WalkRoomState& state);

// What is left to do in a room, as far as its state tells.
usize remainingEnemies(const WalkRoomState& state);
bool alleyCleared(const WalkRoomState& state);
// The player has the girl of the producer in his arms.
bool carriesGirl(const WalkRoomState& state);
bool missionDone(const WalkRoomState& state);
// The player may drive away. Somebody may still talk to him.
bool carReady(const WalkRoom& room, const WalkRoomState& state, const PlayerInventory& inventory, bool talks);
bool stairsOpen(const WalkRoom& room, const WalkRoomState& state);
std::span<const Stairway> blockedStairs(const WalkRoom& room, const WalkRoomState& state);

}
