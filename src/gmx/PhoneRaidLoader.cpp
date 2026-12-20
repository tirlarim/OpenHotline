#include "PhoneRaidLoader.hpp"

#include "scene/Mask.hpp"
#include "scene/PhoneRaid.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <tuple>
#include <utility>

namespace oh::gmx {
namespace {

constexpr std::array names{std::string_view("objEmployee"), std::string_view("objWorker"), std::string_view("objCEO")};

}

void PhoneRaidLoader::loadPictures(const RoomInstance& instance, const RoomDraft& draft) {
  const auto art = [&](std::string_view sprite, std::string_view object) { return draft.resources.animation(sprite, draft.resources.object(object).depth); };
  raid_ = std::make_shared<PhoneRaidArt>();
  raid_->looks = {{{art("sprEmployeeWalk", names[0]), art("sprEmployeeLegs", names[0]), art("sprEmployeeDead", "objDeadBody")},
                   {art("sprWorkerWalk", names[1]), art("sprWorkerLegs", names[1]), art("sprWorkerDead", "objDeadBody")},
                   {art("sprCeoWalk", names[2]), art("sprEFatLegs", names[2]), art("sprCeoDead", "objDeadBody")}}};
  raid_->stabbed = art("sprEmployeeThrowingKnife", "objDeadBody");
  raid_->mask = draft.resources.sprite(instance.mask).mask;
  if (draft.room.id != RoomId::PhoneRaidOffice) return;
  const std::string_view intruder = "objPlayerBoss";
  constexpr i32 floorDepth = 1;
  auto& office = raid_->office.emplace();
  office.arrow = draft.resources.animation("sprArrow", draft.resources.object("objEffectorHouse").depth).front();
  office.computer = art("sprBoss2Computer", "objPlayerBikerHack");
  office.kick = art("sprBikerKick", "objPlayerBikerKick");
  office.legs = art("sprLegs", intruder);
  office.walk = art("sprPWalkUnarmed", intruder);
  office.walkClub = art("sprPWalkClub", intruder);
  office.swing = art("sprPAttackClub", intruder);
  office.kneel = art("sprPKneel", intruder);
  office.stomped = draft.resources.animation("sprPStomped", floorDepth);
  office.head = art("sprMasks", intruder).at(richardMask);
}

bool PhoneRaidLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (draft.room.id != RoomId::PhoneRaidEntrance && draft.room.id != RoomId::PhoneRaidOffice) return false;
  const auto& draw = instance.draw;
  if (const auto* const name = std::ranges::find(names, instance.name); name != names.end()) {
    if (!raid_) loadPictures(instance, draft);
    raid_->people.push_back({static_cast<OfficeRole>(name - names.begin()), draw.position});
    return true;
  }
  if (instance.name == "objGolfBag") {
    golfBag_ = draft.resources.animation(instance.sprite, draw.depth);
    for (auto& frame : golfBag_) {
      frame.position = draw.position;
      frame.rotation = 20;
    }
    return true;
  }
  if (instance.name != "objCeoTable") return false;
  // The desk is furniture like any other, so the caller goes on with it.
  desk_ = {draw.position, draft.maskBounds(instance)};
  return false;
}

std::shared_ptr<const SceneArt> PhoneRaidLoader::finish(const RoomDraft& draft) {
  if (!raid_) return nullptr;
  // Nobody is an enemy here, but the people find their ways like the player.
  draft.walker = draft.room.playerMask;
  if (raid_->office) {
    auto& office = *raid_->office;
    office.bagPosition = golfBag_.at(0).position;
    office.bag = std::move(golfBag_);
    std::tie(office.desk, office.deskBounds) = desk_;
    office.arrow.position = office.desk + glm::vec2(12, -20);
  }
  return std::move(raid_);
}

}
