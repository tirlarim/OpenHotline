#pragma once

#include "AtlasIndex.hpp"
#include "SceneLoader.hpp"
#include "scene/WalkRoom.hpp"

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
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
};

// The pictures of an enemy in one state, and whether he has legs of his own there.
struct ActorArt {
  EnemySprite actor;
  std::string_view object;
  std::string_view sprite;
  bool legs;
};

// The revolver that the player carries from the hall of the mansion to its balcony.
void loadLastGun(const RoomDraft& draft);
void loadActors(const RoomDraft& draft, std::span<const ActorArt> actors);

// Takes the objects of one scene out of a room.
class SceneArtLoader {
public:
  virtual ~SceneArtLoader() = default;
  // Returns true if the instance belongs to the scene and not to the scenery. It can also change the instance for the others.
  virtual bool place(RoomInstance& instance, const RoomDraft& draft) = 0;
  // The scenery is complete. A scene can take parts of it that it shows only sometimes.
  virtual void takeTiles(const RoomDraft&) {}
  // After everything else is in its place. Returns nothing if the room does not have this scene.
  virtual std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) = 0;
};

// One loader for every scene of the game. The scenes of a room have their turns in this order.
std::vector<std::unique_ptr<SceneArtLoader>> sceneArtLoaders();

}
