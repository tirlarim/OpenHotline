#pragma once
#include "AtlasIndex.hpp"
#include "SceneLoader.hpp"
#include "scene/Room.hpp"
#include <types/types.h>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace oh::gmx {

// The room that is being loaded, and where its pictures come from.
struct RoomDraft {
  Room& room;
  Resources& resources;
  const AtlasIndex& atlas;
  // Of the rooms.
  const std::filesystem::path& directory;
  // Of the whole room, not of the camera.
  f32 width;
  // The mask of somebody who walks around in a room without enemies. The ways keep its distance from the walls.
  std::optional<CollisionBox>& walker;

  CollisionBox maskBounds(const RoomInstance& instance) const { return placedMask(resources.sprite(instance.mask).mask, instance.draw); }
  // Bullets and thrown weapons stop at this car.
  void addCarBody(CollisionBox mask, const SpriteDraw& draw) const {
    const auto shape = collisionShape(mask, draw.position, draw.rotation, draw.scale);
    room.carBodies.push_back({enclosingBox(shape), shape});
  }
  // An animation at the place of this instance. Without an angle it also turns like it.
  std::vector<SpriteDraw> placed(const RoomInstance& instance, std::string_view sprite, i32 depth, std::optional<f32> angle = {}) const;
  // The animation of an object that finishes somebody off. The room keeps the mask of each frame.
  std::vector<SpriteDraw> execution(std::string_view sprite, std::string_view object) const;
};

}
