#pragma once
#include "Player.hpp"
#include "Room.hpp"
#include <types/types.h>
#include <vector>

namespace oh {

// What the mask of the player changes for him and for the room.
void wearMask(Player& player, RoomState& state, i32 mask);
// Dennis starts the mission with a knife, and Carl with a drill.
void takeStartWeapon(Player& player, const Room& room);
// The frames of the mask that the player pulls on.
const std::vector<SpriteDraw>& maskCovers(const Player& player, const Room& room);

}
