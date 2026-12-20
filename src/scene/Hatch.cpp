#include "Hatch.hpp"

#include "Angles.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// The secret of Full House: the manhole, the sewer and the man who dies there.
namespace oh {
namespace {

// The player stands here while he works on the grate and while he climbs down, from the middle of the manhole.
constexpr f32 openingPlace = 15;
constexpr f32 climbingPlace = 18;
constexpr f32 grateMoves = 20;
constexpr f32 openingEnds = 27;

}

bool WalkSession::climbs() const {
  return climb_ && climb_->angle == 0 && climb_->wait <= 0;
}

bool WalkSession::hatchReady() const {
  if (!room_->hatch || state_.hatch.used) return false;
  // The biker goes down once, and comes back when he is done with the janitors.
  if (room_->rider) return room_->hatch->down != missionDone() && !janitorsHoldPlayer();
  return room_->hatch->down ? missionDone() : !progressOf(state_).shutsHatch;
}

void WalkSession::hatchHolds(SceneHold& hold) const {
  if (climb_ || state_.hatch.opening) hold.keepsFacing = true;
}

void WalkSession::startClimb() {
  const auto& hatch = *room_->hatch;
  state_.hatch.used = true;
  if (hatch.down && player_.inventory.weapon != WeaponKind::None) {
    state_.weapons.push_back(spawnWeaponDrop(player_.inventory.weapon, player_.position, -45, 2.5F, player_.inventory.ammo, state_.random));
    player_.inventory.weapon = WeaponKind::None;
    player_.inventory.ammo = 0;
  }
  player_.position = hatch.position + glm::vec2(hatch.down ? climbingPlace : 0, 0);
  player_.velocity = {0, 0};
  player_.attacking = false;
  player_.lock.reset();
  climb_ = Climb{.angle = std::remainder(player_.facing, 360.0F)};
}

bool WalkSession::stepHatch() {
  if (!room_->hatch) return false;
  const auto& hatch = *room_->hatch;
  auto& state = state_.hatch;
  if (state.grateSpeed > 0) {
    state.grateShift.x -= state.grateSpeed;
    state.grateAngle += state.grateSpin * state.grateSpeed;
    state.grateSpeed = std::max(0.0F, state.grateSpeed - 0.1F);
  }
  if (player_.death || executing() || player_.shield) return false;
  if (climb_) {
    auto& climb = *climb_;
    climb.angle -= std::clamp(climb.angle, -6.0F, 6.0F);
    player_.facing = climb.angle;
    if (climb.angle != 0) return true;
    if (climb.wait > 0) {
      if (--climb.wait == 0 && (!hatch.down || room_->rider)) state_.sounds.push_back(Sound::Ladder);
    } else {
      climb.frame = std::min(static_cast<f32>(hatch.climb.size() - 1), climb.frame + 0.2F);
    }
    return true;
  }
  if (state.opening) {
    *state.opening += 0.25F;
    if (*state.opening >= grateMoves && !state.open) {
      state.open = true;
      state.grateSpeed = 2.5F;
      state.grateSpin = std::uniform_real_distribution<f32>(-8, 8)(state_.random);
      state_.sounds.push_back(Sound::Manhole);
    }
    if (*state.opening >= openingEnds) {
      state.opening.reset();
      startClimb();
    }
    return true;
  }
  if (!hatchReady() || !overlaps(collisionShape(room_->playerMask, player_.position), hatch.touch)) return false;
  if (!hatch.down || !hatch.covered()) {
    startClimb();
    return true;
  }
  if (player_.inventory.weapon != WeaponKind::Crowbar) return false;
  state.opening = 0.0F;
  player_.position = hatch.position + glm::vec2(openingPlace, 0);
  player_.velocity = {0, 0};
  player_.facing = 90;
  player_.attacking = false;
  player_.lock.reset();
  return true;
}

void WalkSession::appendHatchDraws(std::vector<SpriteDraw>& draws) const {
  const auto shaded = [&](const SpriteDraw& pose) {
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(pose);
  };
  if (!room_->hatch || !room_->hatch->down) return;
  const auto& hatch = *room_->hatch;
  if (hatch.covered()) {
    auto grate = hatch.grate;
    grate.position += state_.hatch.grateShift;
    grate.rotation = state_.hatch.grateAngle;
    if (state_.hatch.open) shaded(grate);
    else draws.push_back(std::move(grate));
  }
  // The arrow shows the manhole only to a player who can open it.
  if (!hatchReady() || state_.hatch.opening || (hatch.covered() && player_.inventory.weapon != WeaponKind::Crowbar)) return;
  auto arrow = hatch.arrow;
  arrow.position = hatch.position + glm::vec2(24 + 3 * gm::cosine(static_cast<f32>(state_.effects.ticks) * 4), 0);
  arrow.rotation = 270;
  draws.push_back(std::move(arrow));
}

}
