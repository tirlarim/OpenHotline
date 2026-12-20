#include "JanitorsLoader.hpp"

#include "scene/Janitors.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool JanitorsLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objJanitor" || !withBiker(draft.room.id)) return false;
  const auto& draw = instance.draw;
  const auto art = [&](std::string_view sprite) { return draft.resources.animation(sprite, draw.depth); };
  if (!janitors_) janitors_ = std::make_shared<JanitorsArt>();
  auto& janitors = *janitors_;
  janitors.places.push_back({draw.position, instance.placement.active()});
  janitors.walk = art(instance.sprite);
  janitors.finger = art("sprJanitorFinger");
  janitors.fall = draft.resources.animation("sprDennisDie", draft.resources.object("objJanitorDennisDie").depth);
  janitors.finish = draft.resources.animation("sprJonatanDie", draft.resources.object("objBikerKillJonatan").depth);
  janitors.mask = draft.resources.sprite(instance.sprite).mask;
  return true;
}

std::shared_ptr<const SceneArt> JanitorsLoader::finish(const RoomDraft&) { return std::move(janitors_); }

}
