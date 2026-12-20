#pragma once
#include "RoomDraft.hpp"

namespace oh::gmx {

// The masks that the player can find.
bool placeHiddenMask(const RoomInstance& instance, const RoomDraft& draft);
// The bodies that wear one, and the hidden letters. Furniture comes first, because some of them are solid.
bool placeHiddenThing(const RoomInstance& instance, const RoomDraft& draft);

}
