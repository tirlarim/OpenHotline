#include "PlayerArtLoader.hpp"
#include "scene/Gunfire.hpp"
#include <fmt/format.h>
#include <array>
#include <string_view>
#include <utility>

namespace oh::gmx {

void loadPlayerArt(const RoomDraft& draft) {
  auto& assets = draft.room.enemyAssets;
  assets.weapons = draft.resources.animation("sprWeapons", draft.resources.object("objWeaponThrow").depth);
  assets.weaponMask = draft.resources.sprite("sprWeaponMask").mask;
  // GMX sprWeapons uses a separate collision mask for each frame.
  assets.bulletMask = draft.resources.sprite("sprBullet").mask;
  struct WeaponName {
    WeaponKind kind;
    std::string_view name;
  };
  constexpr std::array<WeaponName, weaponSlots - 1> weapons{{
      {WeaponKind::Rifle, "M16"}, {WeaponKind::Shotgun, "Shotgun"}, {WeaponKind::Club, "Club"}, {WeaponKind::Pipe, "Pipe"},
      {WeaponKind::Bat, "Bat"}, {WeaponKind::Knife, "Knife"}, {WeaponKind::DoubleBarrel, "DoubleBarrel"}, {WeaponKind::Pistol, "Silencer"},
      {WeaponKind::Uzi, "Uzi"}, {WeaponKind::SubmachineGun, "MP5"}, {WeaponKind::Cue, "Pool"}, {WeaponKind::BrokenCue, "PoolBroke"}, {WeaponKind::Axe, "Axe"}, {WeaponKind::NightStick, "NightStick"}, {WeaponKind::Crowbar, "Crowbar"}, {WeaponKind::Drill, "Drill"}, {WeaponKind::Pan, "Pan"}, {WeaponKind::BoilingPot, "BoilingPot"}, {WeaponKind::Pot, "Pot"}, {WeaponKind::SilencedUzi, "SilencedUzi"}, {WeaponKind::Trophy, "Trophy"}, {WeaponKind::ThrowingKnife, "Throw"}}};
  for (const auto& [kind, name] : weapons) {
    assets.weaponHitMasks[weaponSlot(kind)] = opaqueBounds(draft.atlas, assets.weapons.at(static_cast<usize>(kind)));
  }
  assets.waterMask = draft.resources.sprite("sprBloodDrop2").mask;

  const auto deadDepth = draft.resources.object("objPlayerDead").depth;
  draft.room.deathFrames = {draft.resources.animation("sprPBackBlunt", deadDepth), draft.resources.animation("sprPFrontBlunt", deadDepth),
                       draft.resources.animation("sprPBackCut", deadDepth), draft.resources.animation("sprPBackShotgun", deadDepth),
                       draft.resources.animation("sprPBackMachinegun", deadDepth), draft.resources.animation("sprPBackEaten", deadDepth),
                       draft.resources.animation("sprPDeadExploded", draft.resources.object("objPlayerBombDead").depth),
                       draft.resources.animation("sprPBackCar", deadDepth), draft.resources.animation("sprPBackNinjaKnife", deadDepth)};

  const auto depth = draft.room.body.front().depth;
  draft.room.legs = draft.resources.animation("sprLegs", depth);
  draft.room.masks = draft.resources.animation("sprMasks", depth);
  draft.room.maskSlip = draft.resources.animation("sprPMaskSlip", depth);
  constexpr std::array covers{std::pair{richardMask, "sprRoosterMask"}, std::pair{rasmusMask, "sprOwlMask"}, std::pair{tonyMask, "sprTigerMask"},
                              std::pair{aubreyMask, "sprPigMask"}, std::pair{donJuanMask, "sprHorseMask"},
                              std::pair{grahamMask, "sprRabbitMask"}, std::pair{dennisMask, "sprWolfMask"}, std::pair{georgeMask, "sprGiraffeMask"}, std::pair{tedMask, "sprCollieMask"},
                              std::pair{rufusMask, "sprElephantMask"}, std::pair{ramiMask, "sprCamelMask"}, std::pair{willemMask, "sprMonkeyMask"}, std::pair{peterMask, "sprUnicornMask"}, std::pair{oscarMask, "sprMoleMask"},
                              std::pair{earlMask, "sprWalrusMask"}, std::pair{jonesMask, "sprCrocodileMask"}, std::pair{carlMask, "sprLocustMask"}, std::pair{jakeMask, "sprCobraMask"},
                              std::pair{zackMask, "sprFrogMask"}, std::pair{rickMask, "sprFoxMask"}, std::pair{brandonMask, "sprPantherMask"}, std::pair{charlieMask, "sprOctopusMask"},
                              std::pair{louieMask, "sprChamelionMask"}, std::pair{philMask, "sprFishMask"}, std::pair{nigelMask, "sprBatMask"},
                              std::pair{richterMask, "sprRatMask"}};
  for (const auto& [mask, sprite] : covers) draft.room.maskSlipCovers[static_cast<usize>(mask)] = draft.resources.animation(sprite, depth);
  draft.room.bagWalk = draft.resources.animation("sprPWalkBag", depth);
  draft.room.bagAttack = draft.resources.animation("sprPAttackBag", depth);
  draft.room.bagExecution = draft.resources.animation("sprPBagKill", draft.resources.object("objPBluntKill").depth);
  draft.room.attacks[0] = draft.resources.animation("sprPAttackPunch", depth);
  draft.room.executions[0] = draft.resources.animation("sprPAttackBash", draft.resources.object("objEnemyBash").depth);
  draft.room.heldKnife = draft.resources.animation("sprThrowWeapons", depth).at(7);
  draft.room.bullet = draft.resources.animation("sprBullet", draft.resources.object("objBullet").depth);
  const auto shieldDepth = draft.resources.object("objPlayerShieldMouse").depth;
  draft.room.throat = draft.resources.animation("sprPAttackThroat", draft.resources.object("objPAttackThroat").depth);
  draft.room.snap = draft.resources.animation("sprPAttackSnap", draft.resources.object("objPAttackSnap").depth);
  draft.room.secondBarrel = draft.resources.animation("sprPAttackDoubleBarrel2", depth);
  draft.room.water = draft.resources.animation("sprBloodDrop2", draft.resources.object("objPWater").depth);
  for (const auto& [kind, name] : weapons) {
    const auto slot = weaponSlot(kind);
    const bool tool = kind >= WeaponKind::Crowbar && kind <= WeaponKind::Pot && kind != WeaponKind::Trophy;
    const auto* const execution = kind == WeaponKind::Knife ? "objPKnifeKill" : kind == WeaponKind::BoilingPot ? "objPBoilingPotKill" :
                                  kind == WeaponKind::Cue ? "objPPoolKill" : kind == WeaponKind::BrokenCue ? "objPBrokenPoolKill" :
                                  kind == WeaponKind::Axe ? "objPAxeKill" : kind == WeaponKind::Drill ? "objPDrillKill" : "objPBluntKill";
    draft.room.armedWalks[slot] = draft.resources.animation(fmt::format("sprPWalk{}", name), depth);
    draft.room.attacks[slot] = draft.resources.animation(fmt::format("sprPAttack{}{}", name, name == "DoubleBarrel" ? "1" : ""), depth);
    if (oneHanded(kind)) {
      const auto held = [&](std::string_view action) { return draft.resources.animation(fmt::format("sprPHumanShield{}{}", name, action), shieldDepth); };
      const bool twoBarrels = kind == WeaponKind::DoubleBarrel;
      draft.room.shields[slot] = {held(""), held(twoBarrels ? "Shoot1" : "Shoot"), held(twoBarrels ? "Shoot2" : "Shoot"),
                             draft.resources.animation(fmt::format("sprShieldSnap{}", name), shieldDepth)};
    }
    // Nobody is on the floor where these knives are.
    if (isGun(kind) || kind == WeaponKind::ThrowingKnife) continue;
    draft.room.executions[slot] = draft.resources.animation(kind == WeaponKind::BrokenCue ? "sprPBrokenPoolKill" : tool ? fmt::format("sprPKill{}", name) : fmt::format("sprP{}Kill", name), draft.resources.object(execution).depth);
  }
}

}
