#pragma once
#include "RoomDraft.hpp"
#include <span>
#include <string_view>
#include <vector>

namespace oh::gmx {

// The places that this piece of furniture really takes: the baked shape of its precise mask, relative to the origin, or the
// whole mask, unless a piece of furniture takes another place on purpose.
std::vector<CollisionBox> solidParts(const RoomInstance& instance, const CollisionBox& bounds, std::span<const CollisionBox> shape);
// It is not solid at first, but scrLook makes all furniture solid as soon as somebody looks for the player.
bool becomesSolid(std::string_view name);
// The source counts parked cars as furniture.
bool isCar(std::string_view name);

}
