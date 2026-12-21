#pragma once
#include "RoomDraft.hpp"
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace oh::gmx {

// A place that a piece of furniture takes: the box around it, and its shape if it stands at an angle that is no right angle.
struct SolidPart {
  CollisionBox bounds;
  std::optional<CollisionShape> turned;
};

// The places that this piece of furniture really takes, turned with it: the baked shape of its precise mask in its frame, the
// shape of what all frames show if it plays them, or the whole mask, unless it takes another place on purpose.
std::vector<SolidPart> solidParts(const RoomInstance& instance, const Sprite& mask);
// It is not solid at first, but scrLook makes all furniture solid as soon as somebody looks for the player.
bool becomesSolid(std::string_view name);
// The source counts parked cars as furniture.
bool isCar(std::string_view name);

}
