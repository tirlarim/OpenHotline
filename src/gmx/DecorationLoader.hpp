#pragma once
#include "RoomDraft.hpp"

namespace oh::gmx {

// Scenery that moves and that nobody runs into, although some of it has a mask: the dance floor, steam, banners.
bool placeShow(const RoomInstance& instance, const RoomDraft& draft);
// Furniture and people that move in place, after their solid parts are in the room.
bool placeDecoration(const RoomInstance& instance, const RoomDraft& draft);

}
