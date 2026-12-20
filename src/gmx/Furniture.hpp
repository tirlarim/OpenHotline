#pragma once
#include "RoomDraft.hpp"
#include <string_view>
#include <vector>

namespace oh::gmx {

// The places that this piece of furniture really takes. Its mask is one box around all of them.
std::vector<CollisionBox> solidParts(const RoomInstance& instance, const CollisionBox& bounds);
// It is not solid at first, but scrLook makes all furniture solid as soon as somebody looks for the player.
bool becomesSolid(std::string_view name);
// The source counts parked cars as furniture.
bool isCar(std::string_view name);

}
