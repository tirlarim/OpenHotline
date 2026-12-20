#include "SecretLoader.hpp"
#include "errors/RuntimeError.hpp"
#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

namespace oh::gmx {

bool placeHiddenMask(const RoomInstance& instance, const RoomDraft& draft) {
  const auto& draw = instance.draw;
  if (instance.name != "objSecretMask") return false;
  HiddenMask find{static_cast<i32>(instance.frame), std::nullopt, draw, {}};
  draft.resources.setSprite(find.head, instance.sprite, static_cast<i32>(instance.frame));
  find.head.rotation = 20;
  find.bounds = placedMask(draft.resources.sprite(instance.sprite).mask, find.head);
  draft.room.hiddenMasks.push_back(std::move(find));
  return true;
}

bool placeHiddenThing(const RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name == "objToken") {
    auto frames = draft.resources.animation(instance.sprite, instance.draw.depth);
    for (auto& frame : frames) frame.position = instance.draw.position;
    const auto letter = instance.placement.letter();
    if (letter < 0 || static_cast<usize>(letter) >= letterCount) throw RuntimeError("Unknown hidden letter: {}", letter);
    draft.room.token = HiddenToken{static_cast<usize>(letter), std::move(frames),
                                   placedMask(draft.resources.sprite(instance.sprite).mask, instance.draw)};
    return true;
  }
  // The player reaches a little ahead of himself for the mask of Earl. On the other two bodies he has to stand.
  struct Corpse {
    std::string_view object;
    i32 mask;
    f32 reach;
  };
  constexpr std::array corpses{Corpse{"objWalrusDead", earlMask, 8}, Corpse{"objLocustDead", carlMask, 0}, Corpse{"objCobraDead", jakeMask, 0}};
  if (const auto* const corpse = std::ranges::find(corpses, instance.name, &Corpse::object); corpse != corpses.end()) {
    HiddenMask find{corpse->mask, instance.draw, instance.draw, draft.maskBounds(instance), corpse->reach};
    draft.resources.setSprite(*find.body, instance.sprite, 0);
    draft.resources.setSprite(find.head, instance.sprite, 1);
    draft.room.hiddenMasks.push_back(std::move(find));
    return true;
  }
  return false;
}

}
