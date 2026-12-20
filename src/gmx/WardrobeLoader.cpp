#include "WardrobeLoader.hpp"

#include "scene/Palette.hpp"
#include "scene/Wardrobe.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool WardrobeLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (draft.room.id != RoomId::FourteenthHome && draft.room.id != RoomId::FourteenthHomeHall) return false;
  if (!wardrobe_) {
    const auto depth = draft.resources.object("objPlayerMouseHouse").depth;
    wardrobe_ = std::make_shared<WardrobeArt>();
    wardrobe_->gown = draft.resources.animation("sprPWalkHospital", depth);
    wardrobe_->legs = draft.resources.animation("sprLegsHospital", depth);
  }
  auto& wardrobe = *wardrobe_;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth, f32 rotation = 0) {
    auto frames = draft.resources.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = rotation;
    }
    return frames;
  };
  if (instance.name == "objBackgroundColorClear") {
    // The colors come back when the player has his own clothes again.
    draft.room.gradient = true;
    draft.room.brightGradient = false;
    return true;
  }
  if (instance.name == "objPoliceTape") {
    const auto bounds = draft.maskBounds(instance);
    PoliceTape tape{placed(instance.sprite, draw.depth).front(), placed("sprPoliceTapeRipped", draft.resources.object("objPoliceTapeRipped").depth).front(),
                    placed("sprPRipPoliceTape", draft.resources.object("objPlayerRipTape").depth), bounds};
    tape.torn.color = gm::pack(gm::lightGray);
    wardrobe.tape = std::move(tape);
    for (auto* const list : {&draft.room.obstacles, &draft.room.lowObstacles, &draft.room.furniture}) list->push_back(bounds);
    draft.room.noise = draft.resources.animation("sprNoise", 0);
    return true;
  }
  if (instance.name == "objLaundryBasket") {
    wardrobe.basket = draft.maskBounds(instance);
    wardrobe.arrow = placed("sprArrow", draft.resources.object("objEffectorHouse").depth, 90).front();
    return false;
  }
  if (instance.name == "objPlayerPants") {
    wardrobe.trousers = placed(instance.sprite, draw.depth, 200).front();
    return true;
  }
  if (instance.name != "objPlayerJacket") return false;
  wardrobe.jacket = placed(instance.sprite, draw.depth, 70).front();
  wardrobe.jacketBounds = enclosingBox(collisionShape(draft.resources.sprite(instance.sprite).mask, draw.position, 70));
  return true;
}

std::shared_ptr<const SceneArt> WardrobeLoader::finish(const RoomDraft& draft) {
  if (wardrobe_ && inHomeHall(draft.room.id)) wardrobe_->entrance = draft.room.spawn;
  return std::move(wardrobe_);
}

}
