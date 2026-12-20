#include "ClubOwnerLoader.hpp"

#include "scene/ClubOwner.hpp"

#include <utility>

namespace oh::gmx {

bool ClubOwnerLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objClubOwner") return false;
  const auto depth = instance.draw.depth;
  // The source turns him to the door in his room, but draws him in another direction.
  owner_ = std::make_shared<ClubOwnerArt>();
  owner_->position = instance.draw.position;
  owner_->direction = instance.draw.rotation;
  owner_->talk = draft.resources.animation("sprClubOwnerTalk", depth);
  owner_->fall = draft.resources.animation(instance.sprite, depth);
  owner_->finish = draft.resources.animation("sprClubOwnerDie", draft.resources.object("objPKillOwner").depth);
  owner_->corpse = draft.resources.animation("sprOwnerDead", draft.resources.object("objDeadBody").depth).front();
  return true;
}

std::shared_ptr<const SceneArt> ClubOwnerLoader::finish(const RoomDraft&) { return std::move(owner_); }

}
