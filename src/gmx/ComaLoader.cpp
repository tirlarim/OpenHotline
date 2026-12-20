#include "ComaLoader.hpp"

#include "scene/Homecoming.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool ComaLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objDreamPlayer") return false;
  auto& resources = draft.resources;
  const auto depth = resources.object("objPlayerMouseHouse").depth;
  coma_ = std::make_shared<ComaArt>();
  coma_->speaker = resources.animation(instance.sprite, instance.draw.depth);
  for (auto& frame : coma_->speaker) frame.position = instance.draw.position;
  coma_->mask = resources.sprite(instance.mask).mask;
  coma_->legs = resources.animation("sprLegsHospital", depth);
  coma_->walk = resources.animation("sprPWalkHospital", depth);
  coma_->burst = resources.animation("sprPHeadExplode", depth);
  draft.room.noise = resources.animation("sprNoise", 0);
  draft.room.darkness = Darkness::Coma;
  return true;
}

std::shared_ptr<const SceneArt> ComaLoader::finish(const RoomDraft&) { return std::move(coma_); }

}
