#include "HallLoader.hpp"

#include "scene/Angles.hpp"
#include "scene/Mansion.hpp"

#include <cmath>
#include <string_view>
#include <utility>

namespace oh::gmx {

bool HallLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (draft.room.id != RoomId::MansionHall) return false;
  const auto& draw = instance.draw;
  if (!hall_) {
    const auto art = [&](std::string_view sprite, std::string_view object) { return draft.resources.animation(sprite, draft.resources.object(object).depth); };
    const auto mask = [&](std::string_view sprite) { return draft.resources.sprite(sprite).mask; };
    constexpr std::string_view boss = "objBoss4";
    hall_ = std::make_shared<HallArt>();
    auto& hall = *hall_;
    hall.idle = art("sprBoss4Idle", boss);
    hall.draw = art("sprBoss4GetGuns", boss);
    hall.shoot = art("sprBoss4Shoot1", boss);
    hall.reload = art("sprBoss4Reload1", boss);
    hall.hit = art("sprBoss4Hit1", boss);
    hall.shootOne = art("sprBoss4Shoot2", boss);
    hall.reloadOne = art("sprBoss4Reload2", boss);
    hall.hitAgain = art("sprBoss4Hit2", boss);
    hall.die = art("sprBoss4Die", boss);
    hall.bothGunsMask = mask("sprBoss4Shoot1");
    hall.oneGunMask = mask("sprBoss4Shoot2");
    // A panther gets up from the floor when it attacks.
    hall.sit = art("sprPantherSit", "objPanther");
    hall.walk = draft.resources.animation("sprPantherWalk", 0);
    hall.run = draft.resources.animation("sprPantherRun", 0);
    hall.strikeBack = draft.resources.animation("sprPantherHitback", 0);
    hall.bite = art("sprPantherBite", "objPantherBite");
    hall.dead = art("sprPantherDead", "objDeadBody");
    hall.guard = art("sprBodyguardAttack", "objBodyguard");
    hall.guardThrow = art("sprBodyguardThrow", "objBodyguard");
    hall.guardLegs = art("sprBodyguardLegs", "objBodyguard");
    hall.guardDown = art("sprBodyguardKnockedOut", "objBodyguard").front();
    hall.guardTurn = art("sprBodyguardTurn", "objBodyguardCrawl");
    hall.guardCrawl = art("sprBodyguardCrawl", "objBodyguardCrawl");
    hall.choke = art("sprBodyguardFinish1", "objPKillBodyguard");
    hall.bash = art("sprBodyguardFinish2", "objPBodyguardBash");
    hall.guardDead = art("sprBodyguardDead", "objDeadBody").front();
    hall.guardMask = mask("sprBodyguardAttack");
    hall.knife = art("sprNinjaKnife", "objBodyguardKnife").front();
    hall.knifeMask = mask("sprNinjaKnife");
    hall.call = art("sprPTakePhone", "objPlayerMouse");
    hall.arrow = art("sprArrow", "objEffectorHouse").front();
    hall.glimmer = art("sprGlimmer", "objGlimmer");
    // The player comes from the stairs of the entrance, which lie below this room.
    draft.room.spawn = {224, 552};
  }
  auto& hall = *hall_;
  if (instance.name == "objPanther") {
    hall.panthers.push_back(draw.position);
  } else if (instance.name == "objBoss4") {
    hall.boss = draw.position;
  } else if (instance.name == "objBodyguard") {
    hall.bodyguard = draw.position;
  } else if (instance.name == "objBoss4Chair") {
    hall.chair = draw;
    draft.resources.setSprite(hall.chair, instance.sprite, 0);
    hall.chairBounds = draft.maskBounds(instance);
    for (auto* const list : {&draft.room.obstacles, &draft.room.lowObstacles, &draft.room.furniture}) list->push_back(hall.chairBounds);
    draft.room.slidingFurniture.push_back(hall.chairBounds);
  } else if (instance.name == "objBossPhone") {
    hall.phone = draft.resources.animation(instance.sprite, draw.depth);
    for (auto& frame : hall.phone) frame.position = draw.position;
    hall.phoneBounds = draft.maskBounds(instance);
  } else if (instance.name == "objBoss4Pool") {
    hall.pool = draft.maskBounds(instance);
    return false;
  } else if (instance.name == "objFloatingBottle") {
    // It floats in the free water below the table.
    auto bottle = draw;
    draft.resources.setSprite(bottle, instance.sprite, 0);
    bottle.rotation = 20;
    draft.room.decorations.push_back({.frames = {std::move(bottle)}, .firstFrame = 0, .frameSpeed = 0,
                                 .drift = Decoration::Drift{0.05F * directionVector(130), {hall.pool.left + 14, hall.pool.top + 76, hall.pool.right - 14, hall.pool.bottom - 12}}});
  } else {
    if (instance.name.starts_with("objWallHeavy")) hall.walls.push_back(draft.maskBounds(instance));
    if (instance.name == "objGlassFloor" || instance.name == "objGlassCross") {
      const bool cross = instance.name == "objGlassCross";
      const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(sparkle_); };
      const auto count = std::lround(below(cross ? 7 : 3));
      const auto side = cross ? 96.0F : 32.0F;
      for (i32 index = 0; index < count; ++index) hall.glimmers.push_back({draw.position + glm::vec2(below(side), below(side)), below(360), below(1'000)});
    }
    return false;
  }
  return true;
}

std::shared_ptr<const SceneArt> HallLoader::finish(const RoomDraft& draft) {
  if (!hall_) return nullptr;
  loadLastGun(draft);
  // Nobody is an enemy here, but the panthers and the bodyguard find their ways like the player.
  draft.walker = draft.room.playerMask;
  return std::move(hall_);
}

}
