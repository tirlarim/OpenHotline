#include "HotelLoader.hpp"

#include "scene/Ledge.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

HotelArt& HotelLoader::hotel() {
  if (!hotel_) hotel_ = std::make_shared<HotelArt>();
  return *hotel_;
}

bool HotelLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth) {
    auto frames = draft.resources.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
    }
    return frames;
  };
  if (instance.name == "objJanitorClean" || instance.name == "objJanitorVacuum") {
    hotel().janitor = Janitor{draw.position, instance.name == "objJanitorClean" ? Face::Dennis : Face::Jonatan};
    return false;
  }
  if (instance.name == "objFireAxe") {
    auto touch = draft.maskBounds(instance);
    touch.left += 4;
    touch.right += 4;
    hotel().axeCase = AxeCase{placed(instance.sprite, draw.depth), touch, draw.position - glm::vec2(4, 0)};
    return true;
  }
  if (draft.room.id != RoomId::HotelSuite || instance.name != "objWindowV" || draw.position != glm::vec2(480, 256)) return false;
  const auto playerDepth = draft.resources.object("objPWalkWindow").depth;
  auto touch = draft.maskBounds(instance);
  draft.room.obstacles.push_back(touch);
  touch.left -= 16;
  touch.right -= 16;
  Ledge ledge{.touch = touch, .window = placed(instance.sprite, draw.depth).front(), .shadow = instance.shadow, .sill = placed("sprWindowSill", draw.depth).at(1),
              .casement = placed("sprWindowOpen", draft.resources.object("objWindowOpen").depth), .arrow = draft.resources.animation("sprArrow", draw.depth).front(),
              .start = draw.position + glm::vec2(-6, 16), .climbOut = draft.resources.animation("sprPClimbWindow", playerDepth),
              .walk = draft.resources.animation("sprPWalkLedge", playerDepth), .climbOver = draft.resources.animation("sprPClimbLedge", playerDepth)};
  for (auto& frame : ledge.casement) {
    frame.position.x += 6;
    frame.scale.x = -1;
  }
  ledge.arrow.position = draw.position + glm::vec2(-12, 16);
  ledge.arrow.rotation = 90;
  hotel().ledge = std::move(ledge);
  return true;
}

std::shared_ptr<const SceneArt> HotelLoader::finish(const RoomDraft&) { return std::move(hotel_); }

}
