#pragma once
#include "AtlasIndex.hpp"
#include "SceneLoader.hpp"
#include "scene/WalkRoom.hpp"
#include <types/types.h>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace oh::gmx {

// The room that is being loaded, and where its pictures come from.
struct RoomDraft {
  WalkRoom& room;
  Resources& resources;
  const AtlasIndex& atlas;
  // Of the rooms.
  const std::filesystem::path& directory;
  // Of the whole room, not of the camera.
  f32 width;
  // The mask of somebody who walks around in a room without enemies. The ways keep its distance from the walls.
  std::optional<CollisionBox>& walker;

  CollisionBox maskBounds(const RoomInstance& instance) const { return placedMask(resources.sprite(instance.mask).mask, instance.draw); }
  // An animation at the place of this instance. Without an angle it also turns like it.
  std::vector<SpriteDraw> placed(const RoomInstance& instance, std::string_view sprite, i32 depth, std::optional<f32> angle = {}) const;
};

}
