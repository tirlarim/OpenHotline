#include "RitualLoader.hpp"

#include "scene/Ritual.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool RitualLoader::place(RoomInstance& instance, const RoomDraft&) {
  if (instance.name != "objSacrifice") return false;
  ritual_ = std::make_shared<RitualArt>();
  ritual_->victim = instance.draw.position;
  return false;
}

std::shared_ptr<const SceneArt> RitualLoader::finish(const RoomDraft&) { return std::move(ritual_); }

}
