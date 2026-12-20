#include "EnemyLoader.hpp"
#include <algorithm>
#include <array>
#include <optional>

namespace oh::gmx {
namespace {

constexpr std::array enemyArt{
    ActorArt{EnemySprite::Pee, "objEnemyIdlePee", "sprEIdlePee", false},
    ActorArt{EnemySprite::Smoke, "objEnemyIdleSmoke", "sprEIdleSmoke", false},
    ActorArt{EnemySprite::Club, "objEnemyMelee", "sprEWalkClub", true},
    ActorArt{EnemySprite::Pipe, "objEnemyMelee", "sprEWalkPipe", true},
    ActorArt{EnemySprite::Bat, "objEnemyMelee", "sprEWalkBat", true},
    ActorArt{EnemySprite::Knife, "objEnemyMelee", "sprEWalkKnife", true},
    ActorArt{EnemySprite::Briefcase, "objESubwayStatic", "sprESubwayBriefcase", true},
    ActorArt{EnemySprite::Unarmed, "objEnemy", "sprEWalkUnarmed", true},
    ActorArt{EnemySprite::KnockedOut, "objKnockedOut", "sprEGetUp", false},
    ActorArt{EnemySprite::AttackClub, "objEnemyMelee", "sprEAttackClub", true},
    ActorArt{EnemySprite::AttackPipe, "objEnemyMelee", "sprEAttackPipe", true},
    ActorArt{EnemySprite::AttackBat, "objEnemyMelee", "sprEAttackBat", true},
    ActorArt{EnemySprite::AttackKnife, "objEnemyMelee", "sprEAttackKnife", true},
    ActorArt{EnemySprite::SearchClub, "objEnemyMelee", "sprESearchClub", false},
    ActorArt{EnemySprite::SearchPipe, "objEnemyMelee", "sprESearchPipe", false},
    ActorArt{EnemySprite::SearchBat, "objEnemyMelee", "sprESearchBat", false},
    ActorArt{EnemySprite::SearchKnife, "objEnemyMelee", "sprESearchKnife", false},
    ActorArt{EnemySprite::BackBlunt, "objDeadBody", "sprEBackBlunt", false},
    ActorArt{EnemySprite::FrontBlunt, "objDeadBody", "sprEFrontBlunt", false},
    ActorArt{EnemySprite::BackCut, "objDeadBody", "sprEBackCut", false},
    ActorArt{EnemySprite::BackBashed, "objDeadBody", "sprEBackBashed", false},
    ActorArt{EnemySprite::BluntKill, "objDeadBody", "sprEBluntKill", false},
    ActorArt{EnemySprite::FrontSlit, "objDeadBody", "sprEFrontSlit", false},
    ActorArt{EnemySprite::SubwayDead, "objDeadBody", "sprESubwayDead", false},
    ActorArt{EnemySprite::BackShotgun, "objDeadBody", "sprEBackShotgun", false},
    ActorArt{EnemySprite::FrontShotgun, "objDeadBody", "sprEFrontShotgun", false},
    ActorArt{EnemySprite::Crawl, "objECrawl", "sprECrawl", false},
    ActorArt{EnemySprite::BackThroat, "objDeadBody", "sprEBackThroat", false},
    ActorArt{EnemySprite::FrontSnap, "objDeadBody", "sprEFrontSnap", false},
    ActorArt{EnemySprite::BackCracked, "objDeadBody", "sprEBackCracked", false},
    ActorArt{EnemySprite::BackVomit, "objDeadBody", "sprEBackShotgunVomit", false},
    ActorArt{EnemySprite::BackJerk, "objDeadBody", "sprEBackHeadJerk", false},
    ActorArt{EnemySprite::BackHeadshot, "objDeadBody", "sprEBackHeadshot", false},
    ActorArt{EnemySprite::BackSnapped, "objDeadBody", "sprEBackShieldSnap", false},
    ActorArt{EnemySprite::Rifle, "objEnemy", "sprEWalkM16", true},
    ActorArt{EnemySprite::Shotgun, "objEnemy", "sprEWalkShotgun", true},
    ActorArt{EnemySprite::DoubleBarrel, "objEnemy", "sprEWalkDoubleBarrel", true},
    ActorArt{EnemySprite::GroundPierced, "objPPoolKill", "sprESwordKill", false},
    ActorArt{EnemySprite::DeadPierced, "objDeadBody", "sprEPoolKill", false},
    ActorArt{EnemySprite::Hewn, "objPAxeKill", "sprEAxeKill", false},
    ActorArt{EnemySprite::BackSlashed, "objDeadBody", "sprEBackSlashed", false},
    ActorArt{EnemySprite::GroundImpaled, "objPBrokenPoolKill", "sprEBrokenPoolKill", false},
    ActorArt{EnemySprite::BackImpaled, "objDeadBody", "sprEDeadBackPool", false},
    ActorArt{EnemySprite::FrontImpaled, "objDeadBody", "sprEDeadFrontPool", false},
    ActorArt{EnemySprite::GroundScalded, "objPBoilingPotKill", "sprEGroundBoiling", false},
    ActorArt{EnemySprite::DeadScalded, "objDeadBody", "sprEDeadBoiling", false},
    ActorArt{EnemySprite::Pistol, "objEnemy", "sprEWalkSilencer", true},
    ActorArt{EnemySprite::SearchPistol, "objEnemy", "sprESearchSilencer", false},
    ActorArt{EnemySprite::SearchRifle, "objEnemy", "sprESearchM16", false},
    ActorArt{EnemySprite::SearchShotgun, "objEnemy", "sprESearchShotgun", false},
    ActorArt{EnemySprite::SearchDoubleBarrel, "objEnemy", "sprESearchDoubleBarrel", false},
    ActorArt{EnemySprite::Sit, "objEnemySit", "sprEnemySit", false},
    ActorArt{EnemySprite::Rise, "objEnemySit", "sprEnemyRise", false},
    ActorArt{EnemySprite::BackRifle, "objDeadBody", "sprEBackMachinegun", false},
    ActorArt{EnemySprite::FrontRifle, "objDeadBody", "sprEFrontMachinegun", false},
    ActorArt{EnemySprite::Dog, "objDogPatrol", "sprDogWalk", false},
    ActorArt{EnemySprite::DogEat, "objDogBite", "sprDogEat", false},
    ActorArt{EnemySprite::Kneel, "objEHideM16", "sprEM16Crouching", false},
    ActorArt{EnemySprite::KneelAim, "objEHideM16", "sprEWalkM16", false},
    ActorArt{EnemySprite::Brute, "objEnemyFat", "sprEFatWalk", true},
    ActorArt{EnemySprite::BruteAttack, "objEnemyFat", "sprEFatAttack", true},
    ActorArt{EnemySprite::BruteSearch, "objEnemyFat", "sprESearchFat", false},
    ActorArt{EnemySprite::BruteDying, "objEnemyFat", "sprEFatDie", false},
    ActorArt{EnemySprite::BruteDead, "objDeadBody", "sprEFatDead", false},
    ActorArt{EnemySprite::Doorman, "objEnemyIdleGuard", "sprEStandGuard", false},
    ActorArt{EnemySprite::WaiterBottle, "objWaiter", "sprWaiterWalkWine", true},
    ActorArt{EnemySprite::WaiterTray, "objWaiter", "sprWaiterWalkFood", true},
    ActorArt{EnemySprite::WaiterGun, "objWaiter", "sprWaiterWalkUzi", true},
    ActorArt{EnemySprite::WaiterShotgun, "objDeadBody", "sprWaiterDeadShotgun", false},
    ActorArt{EnemySprite::WaiterRifle, "objDeadBody", "sprWaiterDeadMachinegun", false},
    ActorArt{EnemySprite::EatingGuest, "objFatmanEating", "sprFatmanEating", false},
    ActorArt{EnemySprite::EatingSurrender, "objFatmanEating", "sprFatmanEatingGiveUp", false},
    ActorArt{EnemySprite::EatingDead, "objFatmanEating", "sprFatmanEatingDie", false},
    ActorArt{EnemySprite::CallingGuest, "objFatmanTelephone", "sprFatmanTelephone", false},
    ActorArt{EnemySprite::CallingSurrender, "objFatmanTelephone", "sprFatmanTelephoneGiveUp", false},
    ActorArt{EnemySprite::CallingDead, "objFatmanTelephone", "sprFatmanTelephoneDie", false},
    ActorArt{EnemySprite::ToiletGuest, "objFatmanShit", "sprFatmanShit", false},
    ActorArt{EnemySprite::ToiletSurrender, "objFatmanShit", "sprFatmanShitGiveUp", false},
    ActorArt{EnemySprite::ToiletDead, "objFatmanShit", "sprFatmanShitDie", false},
    ActorArt{EnemySprite::ToiletBeheaded, "objFatmanShit", "sprFatmanShitDecapitated", false},
    ActorArt{EnemySprite::DogShot, "objDeadBody", "sprDogDeadShot", false},
    ActorArt{EnemySprite::DogBlunt, "objDeadBody", "sprDogDeadBlunt", false},
    ActorArt{EnemySprite::DogCut, "objDeadBody", "sprDogDeadCut", false},
    ActorArt{EnemySprite::Drinking, "objEnemySitDrink", "sprEDrinking", false},
    ActorArt{EnemySprite::Phoning, "objEnemyPhone", "sprEnemyCellPhone", false},
    ActorArt{EnemySprite::BackDrilled, "objDeadBody", "sprEBackDrill", false},
};

constexpr std::array stationArt{
    ActorArt{EnemySprite::PoliceRifle, "objPolice", "sprPoliceWalkM16", true},
    ActorArt{EnemySprite::PoliceShotgun, "objPolice", "sprPoliceWalkShotgun", true},
    ActorArt{EnemySprite::PoliceStick, "objPoliceMelee", "sprPoliceWalkNightStick", true},
    ActorArt{EnemySprite::PoliceUnarmed, "objPolice", "sprPoliceWalkUnarmed", true},
    ActorArt{EnemySprite::PoliceAttack, "objPoliceMelee", "sprPoliceAttackNightStick", true},
    ActorArt{EnemySprite::PoliceSearchRifle, "objPolice", "sprPoliceSearchM16", false},
    ActorArt{EnemySprite::PoliceSearchShotgun, "objPolice", "sprPoliceSearchShotgun", false},
    ActorArt{EnemySprite::PoliceSearchStick, "objPoliceMelee", "sprPoliceSearchNightStick", false},
    ActorArt{EnemySprite::PoliceDown, "objKnockedOut", "sprPoliceGetUp", false},
    ActorArt{EnemySprite::PoliceBackBlunt, "objDeadBody", "sprPoliceBackBlunt", false},
    ActorArt{EnemySprite::PoliceFrontBlunt, "objDeadBody", "sprPoliceFrontBlunt", false},
    ActorArt{EnemySprite::PoliceBackShotgun, "objDeadBody", "sprPoliceBackShotgun", false},
    ActorArt{EnemySprite::PoliceFrontShotgun, "objDeadBody", "sprPoliceFrontShotgun", false},
    ActorArt{EnemySprite::PoliceBackRifle, "objDeadBody", "sprPoliceBackMachinegun", false},
    ActorArt{EnemySprite::PoliceFrontRifle, "objDeadBody", "sprPoliceFrontMachinegun", false},
    ActorArt{EnemySprite::PoliceBluntKill, "objDeadBody", "sprPoliceBluntKill", false},
    ActorArt{EnemySprite::PoliceBashed, "objDeadBody", "sprPoliceBackBashed", false},
    ActorArt{EnemySprite::PoliceDrilled, "objDeadBody", "sprPoliceDeadDrill", false},
    ActorArt{EnemySprite::Inspector, "objInspector", "sprPInspectorWalk", true},
    ActorArt{EnemySprite::InspectorAttack, "objInspector", "sprPInspectorAttack", true},
    ActorArt{EnemySprite::InspectorSearch, "objInspector", "sprPInspectorSearch", false},
    ActorArt{EnemySprite::InspectorDying, "objInspector", "sprPInspectorDie", false},
    ActorArt{EnemySprite::InspectorDead, "objDeadBody", "sprPInspectorDead", false},
    ActorArt{EnemySprite::ChiefTalk, "objChief", "sprChiefTalk", false},
    ActorArt{EnemySprite::ChiefArm, "objChief", "sprChiefArm", false},
    ActorArt{EnemySprite::ChiefShoot, "objChief", "sprChiefShoot", false},
    ActorArt{EnemySprite::ChiefDying, "objChief", "sprChiefDie", false},
    ActorArt{EnemySprite::ChiefDead, "objDeadBody", "sprChiefDead", false},
};

// The people of the police station. All of them but the chief wear a uniform.
std::optional<EnemyKind> policeKind(std::string_view name) {
  if (name == "objPolice") return EnemyKind::Gunman;
  if (name == "objPolicePatrol") return EnemyKind::Guard;
  if (name == "objPoliceStationary") return EnemyKind::Sentry;
  if (name == "objPoliceMelee") return EnemyKind::Mobile;
  if (name == "objPoliceMeleeStationary") return EnemyKind::Stationary;
  if (name == "objInspector") return EnemyKind::Brute;
  if (name == "objChief") return EnemyKind::Chief;
  return std::nullopt;
}

std::optional<EnemyKind> enemyKind(std::string_view name, std::string_view sprite) {
  // Other sprites of objEnemy carry guns.
  if (name == "objEnemy") return sprite == "sprEWalkUnarmed" ? EnemyKind::Unarmed : EnemyKind::Gunman;
  if (name == "objEnemyPatrol") return EnemyKind::Guard;
  if (name == "objEnemyStationary") return EnemyKind::Sentry;
  if (name == "objEnemySit") return EnemyKind::Sitting;
  if (name == "objEnemyIdleGuard") return EnemyKind::Doorman;
  if (name == "objEnemyFat") return EnemyKind::Brute;
  if (name == "objWaiter") return EnemyKind::Waiter;
  if (name == "objFatmanEating") return EnemyKind::EatingGuest;
  if (name == "objFatmanTelephone") return EnemyKind::CallingGuest;
  if (name == "objFatmanShit") return EnemyKind::ToiletGuest;
  if (name == "objEnemyIdlePee") return EnemyKind::Pee;
  if (name == "objEnemyIdleSmoke") return EnemyKind::Smoke;
  if (name == "objEnemyMelee") return EnemyKind::Mobile;
  if (name == "objEnemyMeleeStationary") return EnemyKind::Stationary;
  if (name == "objEHideM16") return EnemyKind::Ambusher;
  if (name == "objDogPatrol") return EnemyKind::Dog;
  if (name == "objESubwayStatic") return EnemyKind::Briefcase;
  if (name == "objEnemySitDrink") return EnemyKind::Drinking;
  if (name == "objEnemyPhone") return EnemyKind::Phoning;
  return std::nullopt;
}

}

void loadActors(const RoomDraft& draft, std::span<const ActorArt> actors) {
  for (const auto& actor : actors) {
    const auto& object = draft.resources.object(actor.object);
    const auto& mask = draft.resources.sprite(object.mask.empty() ? actor.sprite : std::string_view(object.mask)).mask;
    draft.room.enemyAssets.actors[static_cast<usize>(actor.actor)] = {draft.resources.animation(actor.sprite, object.depth), mask, actor.legs};
  }
}

bool placeEnemy(const RoomInstance& instance, const RoomDraft& draft) {
  const auto police = policeKind(instance.name);
  const auto kind = police ? police : enemyKind(instance.name, instance.sprite);
  if (!kind || !instance.visible) return false;
  // The source turns the men at the suite in its room, but draws them in a random direction.
  const auto direction = *kind == EnemyKind::Doorman ? flatbuffers::Optional<f32>(instance.draw.rotation) : instance.placement.direction();
  draft.room.enemies.push_back({*kind, instance.draw.position, direction,
                                // The idle men of the Metro have no guns.
                                draft.room.id == RoomId::StationEntrance && (*kind == EnemyKind::Pee || *kind == EnemyKind::Smoke) ? WeaponKind::None :
                                instance.sprite == "sprEWalkSilencer" ? WeaponKind::Pistol :
                                instance.sprite == "sprEWalkDoubleBarrel" ? WeaponKind::DoubleBarrel :
                                instance.sprite == "sprEWalkShotgun" || instance.sprite == "sprPoliceWalkShotgun" ? WeaponKind::Shotgun : WeaponKind::Rifle, instance.sprite == "sprWaiterWalkFood",
                                police && *police != EnemyKind::Chief});
  return true;
}

void loadEnemyArt(const RoomDraft& draft) {
  if (draft.room.enemies.empty()) return;
  auto& assets = draft.room.enemyAssets;
  loadActors(draft, enemyArt);
  assets.legs = draft.resources.animation("sprELegs", draft.resources.object("objEnemyMelee").depth);
  assets.bruteLegs = draft.resources.animation("sprEFatLegs", draft.resources.object("objEnemyFat").depth);
  assets.waiterLegs = draft.resources.animation("sprWaiterLegs", draft.resources.object("objWaiter").depth);
  assets.kneelingLegs = draft.resources.animation("sprEM16CourchingLegs", draft.resources.object("objEHideM16").depth);
  assets.drinkingLegs = draft.resources.animation("sprEDrinkingLegs", draft.resources.object("objEnemySitDrink").depth);
  if (!std::ranges::contains(draft.room.enemies, true, &EnemySpawn::police)) return;
  loadActors(draft, stationArt);
  // The pistols in his hands are no part of the chief.
  for (const auto pose : {EnemySprite::ChiefArm, EnemySprite::ChiefShoot}) {
    assets.actors[static_cast<usize>(pose)].mask = assets.art(EnemySprite::ChiefTalk).mask;
  }
  assets.policeLegs = draft.resources.animation("sprPoliceLegs", draft.resources.object("objPolice").depth);
  draft.room.policeBash = draft.resources.animation("sprPAttackBashPolice", draft.resources.object("objEnemyBash").depth);
  draft.room.policeDrill = draft.resources.animation("sprPDrillKillPolice", draft.resources.object("objPDrillKill").depth);
}

}
