#pragma once
#include "RoomDraft.hpp"

namespace oh::gmx {

// The biker is the player and stands here.
void standRider(glm::vec2 position, const RoomDraft& draft);
bool placeRider(const RoomInstance& instance, const RoomDraft& draft);
// His own pictures take the place of those of the first player.
void loadRiderArt(const RoomDraft& draft);

}
