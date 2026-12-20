#pragma once
#include "RoomDraft.hpp"
#include <memory>
#include <vector>

namespace oh::gmx {

// The revolver that the player carries from the hall of the mansion to its balcony.
void loadLastGun(const RoomDraft& draft);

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
