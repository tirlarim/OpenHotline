#include "StationLoader.hpp"

#include "scene/Station.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

StationArt& StationLoader::station() {
  if (!station_) station_ = std::make_shared<StationArt>();
  return *station_;
}

bool StationLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, f32 rotation = 0) {
    auto frames = draft.resources.animation(sprite, draw.depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = rotation;
    }
    return frames;
  };
  if (instance.name == "objMetalDetector") {
    station().detectors.push_back({placed(instance.sprite).front(), placed("sprMetalDetectorAlarm"), draft.maskBounds(instance)});
    return true;
  }
  const bool keys = instance.name == "objKeys";
  const bool files = instance.name == "objFiles";
  const bool door = instance.name == "objCellDoor";
  if (!keys && !files && !door && instance.name != "objPrisoner") return false;
  if (!station().prison) station().prison.emplace();
  auto& prison = *station().prison;
  // The keys and the files turn by a random angle. A fixed one looks the same on every visit.
  constexpr f32 angle = 20;
  if (keys || files) {
    auto thing = placed(instance.sprite, angle).front();
    const auto bounds = placedMask(draft.resources.sprite(instance.sprite).mask, thing);
    (keys ? prison.keys : prison.files) = std::move(thing);
    (keys ? prison.keysBounds : prison.filesBounds) = bounds;
    return true;
  }
  if (door) {
    const auto bounds = draft.maskBounds(instance);
    prison.door = draft.room.doors.size();
    // The prisoner answers to somebody above the door who has passed its left end.
    prison.cell = {488, 192};
    auto leaf = draw;
    draft.resources.setSprite(leaf, instance.sprite, 0);
    draft.room.doors.push_back({std::move(leaf), bounds, draft.resources.sprite(instance.sprite).mask, true, true, true});
    draft.room.obstacles.push_back(bounds);
    return true;
  }
  const auto art = [&](std::string_view sprite, std::string_view object) { return draft.resources.animation(sprite, draft.resources.object(object).depth); };
  prison.prisoner = draw.position;
  prison.prisonerMask = draft.resources.sprite(instance.sprite).mask;
  prison.walk = art(instance.sprite, "objPrisoner");
  prison.beaten = art("sprAssassinTalk", "objAssassinGround").front();
  prison.shot = art("sprAssassinTalkShot", "objAssassinGround").front();
  prison.strangle = art("sprPStrangleAssassin", "objAssassinDie");
  prison.dead = art("sprAssassinDead", "objDeadBody");
  prison.unlock = art("sprPUnlockDoor", "objPlayerMouse");
  // No wall hides an arrow.
  prison.arrow = art("sprArrow", "objEffectorHouse").front();
  return true;
}

std::shared_ptr<const SceneArt> StationLoader::finish(const RoomDraft&) { return std::move(station_); }

}
