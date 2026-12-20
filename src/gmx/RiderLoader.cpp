#include "RiderLoader.hpp"
#include "EnemyLoader.hpp"
#include <array>
#include <string_view>

namespace oh::gmx {

void standRider(glm::vec2 position, const RoomDraft& draft) {
  const auto& player = draft.resources.object("objPlayerBiker");
  draft.room.spawn = position;
  draft.room.body = draft.resources.animation(player.sprite, player.depth);
  draft.room.playerMask = draft.resources.sprite(player.mask).mask;
}

bool placeRider(const RoomInstance& instance, const RoomDraft& draft) {
  if (!withBiker(draft.room.id) || (instance.name != "objPlayerBiker" && instance.name != "objPlayerBikerHouse")) return false;
  standRider(instance.draw.position, draft);
  return true;
}

void loadRiderArt(const RoomDraft& draft) {
  const auto depth = draft.room.body.front().depth;
  const auto self = [&](std::string_view sprite) { return draft.resources.animation(sprite, depth); };
  const auto kill = [&](std::string_view sprite, std::string_view object) { return draft.resources.animation(sprite, draft.resources.object(object).depth); };
  draft.room.rider = RiderArt{.armed = self("sprBoss2WalkCleaver"), .unarmed = self("sprBoss2Walk"), .bare = self("sprMCWalkNoHelmet"), .helmet = self("sprMCPutOnHelmet"),
                              .swing = self("sprBoss2AttackCleaver"), .toss = self("sprBoss2ThrowKnife"), .slit = kill("sprMCKillCut", "objMCKnifeKill"),
                              .chop = kill("sprMCKillChop", "objMCChopKill"), .stomp = kill("sprMCKillStomp", "objMCStompKill"),
                              .knife = draft.resources.animation("sprBikerKnife", draft.resources.object("objThrowingKnife").depth).front(), .knifeMask = draft.resources.sprite("sprBikerKnife").mask};
  draft.room.legs = self("sprBikerLegs");
  draft.room.spawnInventory.knives = riderKnives;
  const auto deadDepth = draft.resources.object("objPlayerDead").depth;
  constexpr std::array<std::string_view, 6> deaths{"sprMCBackBlunt", "sprMCFrontBlunt", "sprMCBackCut", "sprMCBackShotgun", "sprMCBackMachinegun", "sprMCDeadDog"};
  for (usize index = 0; index < deaths.size(); ++index) draft.room.deathFrames[index] = draft.resources.animation(deaths[index], deadDepth);
  if (draft.room.enemies.empty()) return;
  // His boot and his cleaver leave these bodies instead of the ones from an axe and a club.
  loadActors(draft, std::array{ActorArt{EnemySprite::Hewn, "objDeadBody", "sprEHeadStomp", false}, ActorArt{EnemySprite::BluntKill, "objDeadBody", "sprEChopKill", false}});
}

}
