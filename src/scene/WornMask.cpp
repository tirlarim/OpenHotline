#include "WalkSession.hpp"

#include "Palette.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <span>

// The mask on the face of the player: how he chooses it and what it changes.
namespace oh {

void WalkSession::wearMask(i32 mask) {
  mask_ = mask;
  masked_ = true;
  maskSlip_.reset();
  wounds_ = 0;
  state_.lethalDoors = mask == donJuanMask;
  state_.tameDogs = mask == tedMask;
  state_.deadlyThrows = mask == jakeMask;
  state_.quietShots = mask == peterMask;
  state_.sureShots = mask == rickMask;
  state_.hardToSpot = mask == louieMask;
  state_.effects.gore = mask == jonesMask;
  if (mask != aubreyMask && mask != charlieMask) return;
  // Aubrey finds only guns, and Charlie only what does not fire. A room that the player has seen before keeps them.
  static constexpr std::array guns{WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::DoubleBarrel};
  static constexpr std::array blunt{WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife};
  const auto choices = mask == aubreyMask ? std::span<const WeaponKind>(guns) : std::span<const WeaponKind>(blunt);
  for (auto& weapon : state_.weapons) {
    if (!weapon.untouched || std::ranges::contains(choices, weapon.kind)) continue;
    weapon.kind = choices[std::uniform_int_distribution<usize>(0, choices.size() - 1)(state_.random)];
    weapon.ammo = magazine(weapon.kind);
  }
}

void WalkSession::takeStartWeapon() {
  if ((mask_ != dennisMask && mask_ != carlMask && mask_ != richterMask) || !inventory_.unarmed()) return;
  // A night stick gets past the metal detectors of the police.
  inventory_.weapon = mask_ == carlMask ? WeaponKind::Drill : mask_ == richterMask ? WeaponKind::SilencedUzi :
                      room_->id == RoomId::PoliceEntrance ? WeaponKind::NightStick : WeaponKind::Knife;
  inventory_.ammo = magazine(inventory_.weapon);
}

void WalkSession::chooseMask(UnlockedMasks unlocked, i32 selected) {
  menu_.emplace(unlocked, selected);
  // Nothing from before the menu stays on the screen, such as the title of the chapter.
  hud_ = Hud(score_.points());
  masked_ = false;
}

void WalkSession::maskMenuHolds(SceneHold& hold) const {
  if (menu_) hold.locked = hold.looks = hold.viewFixed = true;
}

void WalkSession::stepMask(const WalkInput& input) {
  if (maskSlip_) {
    *maskSlip_ += 0.15F;
    if (*maskSlip_ >= static_cast<f32>(room_->maskSlip.size())) wearMask(mask_);
  }
  if (!menu_) return;
  if (const auto mask = menu_->step(input.movement.y, input.attackPressed || input.executePressed)) {
    mask_ = *mask;
    maskSlip_ = 0.0F;
  }
  if (menu_->finished()) menu_.reset();
}

const std::vector<SpriteDraw>& WalkSession::maskCovers() const {
  const auto& covers = room_->maskSlipCovers[static_cast<usize>(mask_)];
  return covers.empty() ? room_->maskSlipCovers[richardMask] : covers;
}

// objEffectorHouse, which takes over during talks and in the last fights, does not know this mask.
bool WalkSession::seesDarkness() const {
  return masked_ && mask_ == oscarMask && !sceneHold().lit;
}

std::optional<SceneVignette> WalkSession::gloom() const {
  if (!seesDarkness() || gloom_ == 0) return std::nullopt;
  // Only the red light in the middle of the view is left, and it comes and goes.
  const auto wave = 0.6F + 0.4F * gm::cosine(static_cast<f32>(state_.effects.ticks) * 4);
  const auto edge = gm::pack(gm::white * gloom_);
  return SceneVignette{.view = viewVignette.view, .radius = viewVignette.radius, .radiusVariation = viewVignette.radiusVariation,
                       .edgeColor = edge, .maxEdgeColor = edge, .centerColor = gm::pack(glm::mix(gm::white, gm::aqua, wave) * gloom_)};
}

}
