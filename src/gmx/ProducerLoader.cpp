#include "ProducerLoader.hpp"

#include "scene/Producer.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool ProducerLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objGate" && instance.name != "objBoss1Spawn" && instance.name != "objGirlfriend") return false;
  if (!producer_) producer_ = std::make_shared<ProducerArt>();
  auto& art = *producer_;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 frame, i32 depth, glm::vec2 offset = {0, 0}) {
    auto pose = draft.resources.animation(sprite, depth).at(static_cast<usize>(frame));
    pose.position = draw.position + offset;
    return pose;
  };
  if (instance.name == "objGate") {
    art.gate = placed("sprGate", 0, draw.depth);
    art.openGate = placed("sprGate", 1, draw.depth);
    art.gateBounds = draft.maskBounds(instance);
    draft.room.obstacles.push_back(art.gateBounds);
    return true;
  }
  if (instance.name == "objGirlfriend") {
    art.girl.push_back(placed("sprGirlfriendDrugged", 0, draw.depth));
    for (i32 frame = 0; frame < 2; ++frame) art.girl.push_back(placed("sprGirlfriendTalk", frame, draw.depth));
    art.girlBounds = draft.maskBounds(instance);
    art.arrow = draft.resources.animation("sprArrow", draw.depth).front();
    return true;
  }
  art.idle = placed("sprBoss1Idle", 0, draw.depth);
  art.chair = placed("sprBoss1Chair", 0, draft.resources.object("objBossChair").depth);
  art.chairBounds = placedMask(draft.resources.sprite("sprBoss1Chair").mask, art.chair);
  // The chair appears later, but it is furniture then.
  draft.room.furniture.push_back(art.chairBounds);
  draft.room.lowObstacles.push_back(art.chairBounds);
  // objBoss1Spawn throws the jacket beside the chair.
  art.jacket = placed("sprBossJacket", 0, draft.resources.object("objBossJacket").depth, {-24, 0});
  art.jacket.rotation = 180;
  const auto depth = draft.resources.object("objBoss1").depth;
  const auto fallen = draft.resources.object("objBoss1Down").depth;
  art.mask = draft.resources.sprite(draft.resources.object("objBoss1").mask).mask;
  art.walk = draft.resources.animation("sprBoss1Walk", depth);
  art.legs = draft.resources.animation("sprEFatLegs", depth);
  art.attack = draft.resources.animation("sprBoss1Attack", depth);
  art.taunt = draft.resources.animation("sprBoss1Taunt", depth);
  art.shot = draft.resources.animation("sprBoss1Shot", fallen);
  art.rise = draft.resources.animation("sprBoss1GetUp", fallen);
  art.beg = draft.resources.animation("sprBoss1Beg", fallen);
  art.finish = draft.resources.animation("sprBoss1Finish", draft.resources.object("objBoss1Die").depth);
  art.corpse = draft.resources.animation("sprBoss1Dead", draft.resources.object("objDeadBody").depth).front();
  art.carry = draft.resources.animation("sprPWalkGirlfriend", draft.resources.object("objPlayerMouse").depth);
  return true;
}

std::shared_ptr<const SceneArt> ProducerLoader::finish(const RoomDraft&) { return std::move(producer_); }

}
