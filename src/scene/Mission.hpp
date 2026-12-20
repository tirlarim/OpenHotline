#pragma once
#include "WalkRoom.hpp"
#include <types/types.h>
#include <span>

namespace oh {

// What all scenes of the room say about it.
Progress progressOf(const RoomState& state);

// What is left to do in a room, as far as its state tells.
usize remainingEnemies(const RoomState& state);
bool missionDone(const RoomState& state);
// Opens the way to the car after everybody is dead, with a banner and a sound.
void completeMission(RoomState& state, Hud& hud);
// The player may drive away. Somebody may still talk to him.
bool carReady(const WalkRoom& room, const RoomState& state, const PlayerInventory& inventory, bool talks);
bool stairsOpen(const WalkRoom& room, const RoomState& state);
std::span<const Stairway> blockedStairs(const WalkRoom& room, const RoomState& state);

}
