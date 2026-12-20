#include "TutorialLoader.hpp"

#include "scene/Tutorial.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool TutorialLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objTutorialHobo") return false;
  const auto depth = instance.draw.depth;
  tutorial_ = std::make_shared<TutorialArt>();
  tutorial_->position = instance.draw.position;
  tutorial_->frames = draft.resources.animation(instance.sprite, depth);
  tutorial_->arrow = draft.resources.animation("sprArrow", depth).front();
  draft.room.obstacles.push_back(draft.maskBounds(instance));
  draft.room.lowObstacles.push_back(draft.maskBounds(instance));
  return true;
}

std::shared_ptr<const SceneArt> TutorialLoader::finish(const RoomDraft&) { return std::move(tutorial_); }

}
