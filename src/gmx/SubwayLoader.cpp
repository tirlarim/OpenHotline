#include "SubwayLoader.hpp"

#include "errors/RuntimeError.hpp"
#include "scene/Subway.hpp"

#include <utility>

namespace oh::gmx {

bool SubwayLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (draft.room.id != RoomId::StationEntrance) return false;
  auto& draw = instance.draw;
  if (instance.name == "objTrain") {
    if (draw.position.x >= draft.width * 0.5F) {
      // The right train remains hidden. GMX leaves its body solid.
      draft.room.obstacles.push_back(draft.maskBounds(instance));
      return true;
    }
    // The left train is hidden on first entry and needs a separate collision state during the wave.
    draft.resources.setSprite(draw, instance.sprite, 0);
    if (!train_) train_ = std::make_shared<SubwayArt>();
    train_->draw = draw;
    train_->bounds = draft.maskBounds(instance);
    return true;
  }
  if (instance.name == "objSubwayDoor") {
    if (!train_) train_ = std::make_shared<SubwayArt>();
    auto& train = *train_;
    train.doors.push_back({draw.position, instance.placement.train_door_opens()});
    if (train.frames.empty()) train.frames = draft.resources.animation(instance.sprite, draw.depth);
    return true;
  }
  return false;
}

std::shared_ptr<const SceneArt> SubwayLoader::finish(const RoomDraft& draft) {
  if (!train_) return nullptr;
  if (train_->draw.texture.empty() || train_->frames.size() != 13) throw RuntimeError("Missing Metro train sprite or subway door frames");
  // The body of the train is solid even before it comes.
  draft.room.obstacles.push_back(train_->bounds);
  return std::move(train_);
}

}
