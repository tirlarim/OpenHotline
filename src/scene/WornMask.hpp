#pragma once
#include "Player.hpp"
#include "Room.hpp"
#include <types/types.h>
#include <vector>

namespace oh {

// What the mask of the player changes for him and for the room.
void wearMask(Player& player, RoomState& state, i32 mask);
// The ammo patch in the alarm of objEnemy gives the gun of everybody a third more rounds once while the player wears
// Rami. That also covers a man who takes up arms later, because GMX makes a new enemy for him.
void fillEnemyGuns(const Player& player, RoomState& state);
// How much of the time for the next kill of a chain goes in a step. Zack has a third more time in scrScoreDrawStory of
// objEffector. objEffectorHouse, which counts during talks and the last fights, draws the score with scrScoreDraw, and
// there Zack has two thirds more.
f32 comboTick(const Player& player, bool house);
// Dennis starts the mission with a knife, and Carl with a drill.
void takeStartWeapon(Player& player, const Room& room);
// The frames of the mask that the player pulls on.
const std::vector<SpriteDraw>& maskCovers(const Player& player, const Room& room);

}
