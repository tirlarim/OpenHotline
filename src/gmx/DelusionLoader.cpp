#include "DelusionLoader.hpp"

#include "scene/Delusion.hpp"
#include "scene/Shop.hpp"

#include <utility>

namespace oh::gmx {

bool DelusionLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objBoss2Corpse" && instance.name != "objAssassinWait") return false;
  if (!delusion_) delusion_ = std::make_shared<DelusionArt>();
  auto& art = *delusion_;
  draft.room.noise = draft.resources.animation("sprNoise", 0);
  const bool stranger = instance.name == "objAssassinWait";
  auto& frames = stranger ? art.stranger : art.corpse;
  frames = draft.resources.animation(instance.sprite, instance.draw.depth);
  for (auto& frame : frames) frame.position = instance.draw.position;
  if (!stranger) return true;
  art.strangerBounds = draft.maskBounds(instance);
  draft.room.obstacles.push_back(art.strangerBounds);
  draft.room.lowObstacles.push_back(art.strangerBounds);
  return true;
}

std::shared_ptr<const SceneArt> DelusionLoader::finish(const RoomDraft& draft) {
  // The clerk belongs to the shop, which comes first.
  if (delusion_) delusion_->counter = findArt<ShopArt>(draft.room.scenes)->counter;
  return std::move(delusion_);
}

}
