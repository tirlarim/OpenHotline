#include "MurderLoader.hpp"

#include "scene/Homecoming.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool MurderLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  const auto& draw = instance.draw;
  if (draft.room.id != RoomId::Homecoming || (instance.name != "objGirlfriendDead" && instance.name != "objAssassinSitUzi")) return false;
  if (!murder_) murder_ = std::make_shared<MurderArt>();
  auto& murderer = *murder_;
  if (instance.name == "objGirlfriendDead") {
    murderer.girl = draw.position;
    return false;
  }
  const auto picture = [&](std::string_view sprite) { return draft.resources.animation(sprite, draw.depth).front(); };
  murderer.position = draw.position;
  murderer.mask = draft.resources.sprite(instance.mask).mask;
  murderer.sitting = picture(instance.sprite);
  murderer.legs = picture("sprAssassinSitLegs");
  murderer.aiming = picture("sprAssassinUzi");
  murderer.head = picture("sprRichterMask");
  return true;
}

std::shared_ptr<const SceneArt> MurderLoader::finish(const RoomDraft&) { return std::move(murder_); }

}
