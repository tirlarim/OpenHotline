#pragma once

#include "Player.hpp"
#include "WalkRoom.hpp"

#include <types/types.h>

#include <vector>

namespace oh {

// What the mask of the player changes for him and for the room.
void wearMask(Player& player, WalkRoomState& state, i32 mask);
// Dennis starts the mission with a knife, and Carl with a drill.
void takeStartWeapon(Player& player, const WalkRoom& room);
// The frames of the mask that the player pulls on.
const std::vector<SpriteDraw>& maskCovers(const Player& player, const WalkRoom& room);

}
