#include "BalconyLoader.hpp"

#include "scene/Mansion.hpp"

#include <utility>

namespace oh::gmx {

bool BalconyLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (draft.room.id != RoomId::MansionBalcony) return false;
  // Whoever starts here has been in the hall before.
  draft.room.spawnInventory.lastGun = true;
  if (instance.name != "objOldman") return false;
  const auto player = draft.resources.object("objPlayerMouse").depth;
  const auto& picture = draft.resources.object("objPicture");
  balcony_ = std::make_shared<BalconyArt>();
  auto& art = *balcony_;
  art.oldMan = instance.draw.position;
  art.talk = draft.resources.animation(instance.sprite, instance.draw.depth);
  art.death = draft.resources.animation("sprOldmanDeath", instance.draw.depth);
  art.mask = draft.resources.sprite(instance.sprite).mask;
  art.shot = draft.resources.animation("sprPAttackBossgun", player);
  art.throwMask = draft.resources.animation("sprPThrowMask", player);
  art.masks = draft.resources.animation("sprMaskDropBack", player);
  art.ending = draft.resources.animation("sprPEnding", player);
  art.smoke = draft.resources.animation("sprSmokeHit", -3);
  art.photo = {draft.resources.animation("sprPhotoFlip1", picture.depth), draft.resources.animation("sprPhotoFlip2", picture.depth), draft.resources.animation("sprPhotoFlip3", picture.depth)};
  for (auto* const frames : {&art.talk, &art.death}) {
    for (auto& frame : *frames) {
      frame.position = instance.draw.position;
      frame.rotation = instance.draw.rotation;
    }
  }
  return true;
}

std::shared_ptr<const SceneArt> BalconyLoader::finish(const RoomDraft& draft) {
  if (balcony_) loadLastGun(draft);
  return std::move(balcony_);
}

}
