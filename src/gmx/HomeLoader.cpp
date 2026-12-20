#include "HomeLoader.hpp"

#include "scene/Home.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {
namespace {

std::optional<HomeNote> paperNote(std::string_view name) {
  if (name == "objPlayerForm" || name == "objMCForm") return HomeNote::Newsletter;
  if (name == "objKitchenCounterClip3") return HomeNote::SixBodies;
  if (name == "objLivingRoomClip1") return HomeNote::Monster;
  if (name == "objKitchenCounterClip1") return HomeNote::Massacre;
  if (name == "objLivingRoomClip2") return HomeNote::Producer;
  if (name == "objKitchenCounterClip2") return HomeNote::Bomb;
  if (name == "objKitchenShelfClip") return HomeNote::MaskMurders;
  if (name == "objBedClip") return HomeNote::ShootOut;
  if (name == "objInvestigationFileSpread") return HomeNote::PoliceFiles;
  return std::nullopt;
}

}

HomeArt& HomeLoader::art(const RoomDraft& draft) {
  if (home_) return *home_;
  home_ = std::make_shared<HomeArt>();
  // Nobody calls any more after the murder.
  home_->message = draft.room.id != RoomId::FourteenthHome && draft.room.id != RoomId::FifteenthHome;
  return *home_;
}

bool HomeLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name == "objPimpPhone" && withBiker(draft.room.id)) {
    placeRiderPhone(instance, draft);
    return true;
  }
  if (instance.name == "objFatCorpseEat") art(draft).corpse = instance.draw.position;
  if (!atHome(draft.room.id) || (instance.name != "objAnsweringMachine" && instance.name != "objBox" && !paperNote(instance.name))) return false;
  placeThing(instance, draft);
  return true;
}

void HomeLoader::placeThing(const RoomInstance& instance, const RoomDraft& draft) {
  auto& home = art(draft);
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth, f32 angle) {
    auto frames = draft.resources.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = angle;
    }
    return frames;
  };
  // objEffectorHouse draws the arrows over everything in the room.
  home.arrow = draft.resources.animation("sprArrow", draft.resources.object("objEffectorHouse").depth);
  if (instance.name == "objAnsweringMachine") {
    home.machine = placed("sprDrawersH24Phone", draw.depth, 0);
    home.machineOff = placed("sprDrawersH24PhoneOff", draw.depth, 0).front();
    home.machineBounds = draft.maskBounds(instance);
    home.call = draft.resources.animation("sprPTakePhone", draft.resources.object("objPlayerMouseHouse").depth);
    draft.room.obstacles.push_back(home.machineBounds);
    draft.room.lowObstacles.push_back(home.machineBounds);
    draft.room.furniture.push_back(home.machineBounds);
    return;
  }
  // objBox and the papers turn by a random angle. A fixed one looks the same on every visit.
  constexpr f32 angle = 20;
  if (const auto note = paperNote(instance.name)) {
    auto sheet = placed(instance.sprite, draw.depth, note == HomeNote::PoliceFiles ? 0 : angle).front();
    const auto bounds = placedMask(draft.resources.sprite(instance.sprite).mask, sheet);
    home.papers.push_back({*note, std::move(sheet), bounds});
    return;
  }
  home.box = placed("sprBox", draw.depth, angle).front();
  home.openBox = placed("sprBoxOpen", draw.depth, angle);
  home.boxBounds = placedMask(draft.resources.sprite("sprBox").mask, home.box);
}

void HomeLoader::placeRiderPhone(const RoomInstance& instance, const RoomDraft& draft) {
  auto& home = art(draft);
  const auto placed = [&](std::string_view sprite) {
    auto frames = draft.resources.animation(sprite, instance.draw.depth);
    for (auto& frame : frames) frame.position = instance.draw.position;
    return frames;
  };
  home.machine = placed(instance.sprite);
  home.machineOff = placed("sprPimpPhoneOff").front();
  home.machineBounds = draft.maskBounds(instance);
  home.call = draft.resources.animation("sprMCPickUpPhone", draft.resources.object("objPlayerBikerHouse").depth);
  home.arrow = draft.resources.animation("sprArrow", draft.resources.object("objEffectorHouse").depth);
  draft.room.obstacles.push_back(home.machineBounds);
}

std::shared_ptr<const SceneArt> HomeLoader::finish(const RoomDraft&) { return std::move(home_); }

}
