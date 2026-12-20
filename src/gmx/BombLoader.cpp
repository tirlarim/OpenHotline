#include "BombLoader.hpp"

#include "scene/Bomb.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool BombLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  // objExplosion breaks the window at this place.
  const bool window = draft.room.id == RoomId::BombHouseFloor && instance.name == "objWindowV" && instance.draw.position == glm::vec2(64, 224);
  const bool tinker = instance.name == "objEBombTinker";
  const bool guard = instance.name == "objEStandGuardBomb";
  const bool carrier = instance.name == "objBombGuy";
  const bool cables = instance.name == "objBombCables";
  const bool explosion = instance.name == "objExplosion";
  if (!window && !tinker && !guard && !carrier && !cables && !explosion) return false;
  if (!bomb_) bomb_ = std::make_shared<BombArt>();
  auto& art = *bomb_;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth, f32 angle = 0) {
    auto frames = draft.resources.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = angle;
    }
    return frames;
  };
  if (explosion) {
    art.position = draw.position;
    art.flames = placed("sprRoomExplosion", draw.depth);
    art.smoke = placed("sprExplosionSmoke", draw.depth);
    const auto& leaf = draft.resources.object("objDestroyedDoor");
    art.leaf = draft.resources.animation(leaf.sprite, leaf.depth);
  } else if (window) {
    art.window = placed(instance.sprite, draw.depth).front();
    art.brokenWindow = placed("sprWindowExplode", draft.resources.object("objWindowExplode").depth);
    draft.room.obstacles.push_back(draft.maskBounds(instance));
  } else if (carrier) {
    art.carrier = placed(instance.sprite, draw.depth);
    art.remains = placed("sprBombGuyDie", draft.resources.object("objBombGuyDie").depth);
    art.crater = placed("sprBombGround", draft.resources.object("objBombGround").depth).front();
    draft.room.furniture.push_back(draft.maskBounds(instance));
  } else if (cables) {
    art.cables = placed(instance.sprite, draw.depth).front();
    art.brokenCables = placed("sprBombCablesBroken", draw.depth);
  } else if (tinker) {
    art.tinker = placed(instance.sprite, draw.depth, -45);
    art.tinkerBody = placed("sprExplodedBody2", draw.depth, 45).front();
    art.tinkerMask = draft.resources.sprite("sprExplodedBody2").mask;
  } else {
    art.guard = placed(instance.sprite, draw.depth, draw.rotation).front();
    art.guardBody = placed("sprExplodedBody1", draw.depth, -90).front();
    art.guardMask = draft.resources.sprite("sprExplodedBody1").mask;
  }
  return true;
}

std::shared_ptr<const SceneArt> BombLoader::finish(const RoomDraft&) { return std::move(bomb_); }

}
