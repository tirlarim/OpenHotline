#include "HideoutLoader.hpp"

#include "scene/Hideout.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool HideoutLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objSushiGuy" || !withBiker(draft.room.id)) return false;
  const auto art = [&](std::string_view sprite) { return draft.resources.animation(sprite, instance.draw.depth); };
  hideout_ = std::make_shared<HideoutArt>();
  hideout_->position = instance.draw.position;
  hideout_->mask = draft.resources.sprite(instance.sprite).mask;
  hideout_->shake = art(instance.sprite);
  hideout_->calm = art("sprSushiGuy");
  hideout_->held = art("sprSushiGuyHold");
  return true;
}

std::shared_ptr<const SceneArt> HideoutLoader::finish(const RoomDraft&) { return std::move(hideout_); }

}
