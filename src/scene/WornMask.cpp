#include "RoomSession.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "WornMask.hpp"
#include <glm/common.hpp>
#include <algorithm>
#include <array>
#include <span>

// The mask on the face of the player: how he chooses it and what it changes.
namespace oh {

void wearMask(Player& player, RoomState& state, i32 mask) {
  player.mask = mask;
  player.masked = true;
  player.maskSlip.reset();
  player.wounds = 0;
  state.lethalDoors = mask == donJuanMask;
  state.tameDogs = mask == tedMask;
  state.deadlyThrows = mask == jakeMask;
  state.quietShots = mask == peterMask;
  state.sureShots = mask == rickMask;
  state.hardToSpot = mask == louieMask;
  state.effects.gore = mask == jonesMask;
  if (mask != aubreyMask && mask != charlieMask) return;
  // Aubrey finds only guns, and Charlie only what does not fire. A room that the player has seen before keeps them.
  static constexpr std::array guns{WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::DoubleBarrel};
  static constexpr std::array blunt{WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife};
  const auto choices = mask == aubreyMask ? std::span<const WeaponKind>(guns) : std::span<const WeaponKind>(blunt);
  for (auto& weapon : state.weapons) {
    if (!weapon.untouched || std::ranges::contains(choices, weapon.kind)) continue;
    weapon.kind = choices[std::uniform_int_distribution<usize>(0, choices.size() - 1)(state.random)];
    weapon.ammo = magazine(weapon.kind);
  }
}

void fillEnemyGuns(const Player& player, RoomState& state) {
  if (!player.masked || player.mask != ramiMask) return;
  for (auto& enemy : state.enemies) {
    if (enemy.moreRounds || !isGun(enemy.weapon)) continue;
    enemy.ammo = moreAmmo(enemy.ammo);
    enemy.moreRounds = true;
  }
}

f32 comboTick(const Player& player, bool house) {
  if (!player.masked || player.mask != zackMask) return 1;
  return house ? 0.6F : 0.75F;
}

void takeStartWeapon(Player& player, const Room& room) {
  if ((player.mask != dennisMask && player.mask != carlMask && player.mask != richterMask) || !player.inventory.unarmed()) return;
  // A night stick gets past the metal detectors of the police.
  player.inventory.weapon = player.mask == carlMask ? WeaponKind::Drill : player.mask == richterMask ? WeaponKind::SilencedUzi :
                      room.id == RoomId::PoliceEntrance ? WeaponKind::NightStick : WeaponKind::Knife;
  player.inventory.ammo = magazine(player.inventory.weapon);
}

const std::vector<SpriteDraw>& maskCovers(const Player& player, const Room& room) {
  const auto& covers = room.maskSlipCovers[static_cast<usize>(player.mask)];
  return covers.empty() ? room.maskSlipCovers[richardMask] : covers;
}

void RoomSession::chooseMask(UnlockedMasks unlocked, i32 selected) {
  menu_.emplace(unlocked, selected);
  // Nothing from before the menu stays on the screen, such as the title of the chapter.
  hud_ = Hud(score_.points());
  player_.masked = false;
}

void RoomSession::maskMenuHolds(SceneHold& hold) const {
  if (menu_) {
    hold.player.limitTo(PlayerControl::Look);
    hold.camera.limitTo(CameraMode::Fixed);
  }
}

void RoomSession::stepMask(const PlayerInput& input) {
  if (player_.maskSlip) {
    *player_.maskSlip += 0.15F;
    if (*player_.maskSlip >= static_cast<f32>(room_->maskSlip.size())) wearMask(player_.mask);
  }
  if (!menu_) return;
  // A finger taps the mask that it chooses, and only as it leaves: one that slides drags the column instead. A mouse
  // button clicks as it goes down, and also confirms beside the column.
  const auto click = input.tap ? input.tap : input.attackPressed ? input.look : std::nullopt;
  const bool confirm = input.executePressed || (input.attackPressed && !input.assist);
  if (const auto mask = menu_->step(input.movement.y, confirm, click, input.view, input.drag)) {
    player_.mask = *mask;
    player_.maskSlip = 0.0F;
  }
  if (menu_->finished()) menu_.reset();
}

// objEffectorHouse, which takes over during talks and in the last fights, does not know this mask.
bool RoomSession::seesDarkness() const {
  return player_.masked && player_.mask == oscarMask && !sceneHold().picture.lit;
}

std::optional<SceneVignette> RoomSession::gloom() const {
  if (!seesDarkness() || gloom_ == 0) return std::nullopt;
  // Only the red light in the middle of the view is left, and it comes and goes.
  const auto wave = 0.6F + 0.4F * gm::cosine(static_cast<f32>(state_.effects.ticks) * 4);
  const auto edge = gm::pack(gm::white * gloom_);
  return SceneVignette{.view = viewVignette.view, .radius = viewVignette.radius, .radiusVariation = viewVignette.radiusVariation,
                       .edgeColor = edge, .maxEdgeColor = edge, .centerColor = gm::pack(glm::mix(gm::white, gm::aqua, wave) * gloom_)};
}

}
