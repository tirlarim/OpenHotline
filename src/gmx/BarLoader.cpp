#include "BarLoader.hpp"
#include "RiderLoader.hpp"
#include "scene/Bar.hpp"
#include <string_view>
#include <utility>

namespace oh::gmx {

bool BarLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objMCBartender" || !withBiker(draft.room.id)) return false;
  bar_ = std::make_shared<BarArt>();
  bar_->position = instance.draw.position;
  bar_->shake = draft.resources.animation(instance.sprite, instance.draw.depth);
  bar_->push = draft.resources.animation("sprMCPushPig", instance.draw.depth);
  bar_->keeper = draft.resources.animation("sprBartender", draft.resources.object("objBartender").depth);
  // The biker himself is in these pictures, so this is his place too.
  standRider(instance.draw.position, draft);
  return true;
}

std::shared_ptr<const SceneArt> BarLoader::finish(const RoomDraft&) { return std::move(bar_); }

}
