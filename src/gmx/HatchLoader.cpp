#include "HatchLoader.hpp"

#include "scene/Hatch.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool HatchLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  const bool manhole = instance.name == "objManhole" && withBiker(draft.room.id);
  if (instance.name != "objSecretSewer" && instance.name != "objLadder" && !manhole) return false;
  hatch_ = std::make_shared<HatchArt>();
  hatch_->position = instance.draw.position;
  hatch_->touch = draft.maskBounds(instance);
  hatch_->destination = destinationPath(draft.directory, instance.placement);
  hatch_->down = instance.name != "objLadder";
  if (!hatch_->down) placeLadder(draft);
  else if (manhole) placeManhole(instance, draft);
  else placeSewer(instance, draft);
  // Its picture and its walls are those of any other thing.
  return false;
}

void HatchLoader::placeLadder(const RoomDraft& draft) {
  hatch_->touch.left -= 8;
  hatch_->touch.right -= 8;
  hatch_->climb = draft.resources.animation(withBiker(draft.room.id) ? "sprMCClimbUp" : "sprPlayerClimbUp", draft.resources.object("objPlayerMouse").depth);
}

void HatchLoader::placeSewer(const RoomInstance& instance, const RoomDraft& draft) {
  auto& resources = draft.resources;
  const auto depth = resources.object("objPlayerMouse").depth;
  const auto grateDepth = resources.object("objSewerGrate").depth;
  hatch_->touch.left += 6;
  hatch_->touch.right += 6;
  hatch_->climb = resources.animation("sprPlayerClimbDown", depth);
  hatch_->grate = resources.animation("sprSecretSewerGrate", grateDepth).front();
  hatch_->grate.position = instance.draw.position;
  hatch_->open = resources.animation("sprPOpenSewer", depth);
  hatch_->arrow = resources.animation("sprArrow", grateDepth).front();
  // The Room Start event of objSecretSewer puts the player here.
  draft.room.ladder = {580, 528};
}

void HatchLoader::placeManhole(const RoomInstance& instance, const RoomDraft& draft) {
  auto& touch = hatch_->touch;
  hatch_->position = glm::vec2(touch.left + touch.right, touch.top + touch.bottom) * 0.5F - glm::vec2(3, 0);
  // He comes from the right. The source asks for his middle in a strip of eight pixels, so he often stood beside it in vain.
  touch.left += 4;
  touch.right += 4;
  hatch_->climb = draft.resources.animation("sprMCClimbDown", draft.resources.object("objPlayerBikerHouse").depth);
  hatch_->arrow = draft.resources.animation("sprArrow", instance.draw.depth).front();
  // The Room Start event of objManhole puts him here.
  draft.room.ladder = {288, 400};
}

std::shared_ptr<const SceneArt> HatchLoader::finish(const RoomDraft& draft) {
  // A ladder brings the player to the place where he starts in this room.
  if (hatch_ && !hatch_->down) draft.room.ladder = draft.room.spawn;
  return std::move(hatch_);
}

}
