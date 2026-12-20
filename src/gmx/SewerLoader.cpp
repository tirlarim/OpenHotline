#include "SewerLoader.hpp"

#include "scene/Sewer.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool SewerLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objCrocodileMan") return false;
  sewer_ = std::make_shared<SewerArt>();
  sewer_->talk = draft.resources.animation(instance.sprite, instance.draw.depth);
  sewer_->die = draft.resources.animation("sprCrocodileManDie", instance.draw.depth);
  for (auto* frames : {&sewer_->talk, &sewer_->die}) {
    for (auto& frame : *frames) frame.position = instance.draw.position;
  }
  const auto bounds = draft.maskBounds(instance);
  draft.room.obstacles.push_back(bounds);
  draft.room.lowObstacles.push_back(bounds);
  return true;
}

std::shared_ptr<const SceneArt> SewerLoader::finish(const RoomDraft&) { return std::move(sewer_); }

}
