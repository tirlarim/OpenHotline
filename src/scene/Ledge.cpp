#include "Ledge.hpp"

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

// The secrets of the hotel: the way over the ledge, the two janitors and the fire axe.
namespace oh {
namespace {

constexpr f32 climbSpeed = 0.2F;
constexpr f32 climbOutEnds = 19;
constexpr f32 climbOverEnds = 10;
// The player cannot go further along the wall. At its lower end is the balcony.
constexpr f32 ledgeTop = 192;
constexpr f32 ledgeBottom = 464;
constexpr glm::vec2 balcony{30, 34};
constexpr f32 janitorSight = 80;

}

bool WalkSession::openWindow() {
  const auto& ledge = room_->ledge;
  if (!ledge || state_.hotel.windowSteps || !overlaps(collisionShape(room_->playerMask, player_.position), ledge->touch)) return false;
  letGoOfWeapon(player_, state_, -1);
  state_.hotel.windowSteps = 0;
  player_.position = ledge->start;
  player_.velocity = {0, 0};
  player_.facing = 0;
  player_.attacking = false;
  player_.secondaryHold = 0;
  player_.lock.reset();
  ledgeWalk_ = LedgeWalk{};
  return true;
}

void WalkSession::ledgeHolds(SceneHold& hold) const {
  if (ledgeWalk_) hold.safe = hold.keepsFacing = true;
}

bool WalkSession::stepLedge(const WalkInput& input) {
  if (state_.hotel.windowSteps) ++*state_.hotel.windowSteps;
  if (!ledgeWalk_) return false;
  auto& walk = *ledgeWalk_;
  player_.facing = 0;
  const bool listening = talking();
  talk_.step(player_, input);
  switch (walk.phase) {
    case LedgeWalk::Phase::Out:
      walk.frame += climbSpeed;
      if (walk.frame >= climbOutEnds) walk = {LedgeWalk::Phase::Along};
      break;
    case LedgeWalk::Phase::Along:
      meetJanitor();
      if (listening || talking() || input.movement.y == 0) break;
      walk.frame += climbSpeed;
      player_.position.y = std::max(ledgeTop, player_.position.y + std::copysign(1.0F, input.movement.y));
      if (player_.position.y >= ledgeBottom) walk = {LedgeWalk::Phase::Over};
      break;
    case LedgeWalk::Phase::Over:
      walk.frame += climbSpeed;
      if (walk.frame < climbOverEnds) break;
      ledgeWalk_.reset();
      player_.position += balcony;
      player_.reload = 20;
      break;
  }
  return true;
}

void WalkSession::meetJanitor() {
  if (!room_->janitor || state_.hotel.janitorMet) return;
  const auto& janitor = *room_->janitor;
  const auto delta = player_.position - janitor.position;
  if (glm::length(delta) >= janitorSight) return;
  // The one in the suite works behind a window and sees only what is right in front of it.
  if (ledgeWalk_ && std::abs(std::remainder(directionOf(delta), 360.0F)) > 15) return;
  state_.hotel.janitorMet = true;
  talk_.say(player_, {.pages = texts().speeches->janitor, .face = janitor.face, .frame = 0});
}

void WalkSession::quietJanitor() {
  if (!room_->janitor) return;
  janitorVolume_ = state_.hotel.janitorMet && talking() ? std::max(0.35F, janitorVolume_ - 0.01F) : std::min(1.0F, janitorVolume_ + 0.05F);
}

void WalkSession::openAxeCase() {
  if (!room_->axeCase || state_.hotel.axeTaken || !overlaps(collisionShape(room_->playerMask, player_.position), room_->axeCase->touch)) return;
  state_.hotel.axeTaken = true;
  state_.sounds.push_back(Sound::DoorOpen);
  state_.weapons.push_back({WeaponKind::Axe, room_->axeCase->drop, 0, 0, 90, 1, 1, 0});
}

SpriteDraw WalkSession::ledgePose() const {
  const auto& walk = *ledgeWalk_;
  const auto& art = *room_->ledge;
  const auto& frames = walk.phase == LedgeWalk::Phase::Out ? art.climbOut : walk.phase == LedgeWalk::Phase::Along ? art.walk : art.climbOver;
  auto pose = frames[static_cast<usize>(walk.frame) % frames.size()];
  pose.position = player_.position;
  return pose;
}

void WalkSession::appendLedgePlayer(std::vector<SpriteDraw>& draws) const {
  const auto add = [&](const SpriteDraw& pose, u32 shadow) {
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = shadow;
    draws.push_back(std::move(shade));
    draws.push_back(pose);
  };
  const auto pose = ledgePose();
  add(pose, 0x80000000);
  if (!player_.masked) return;
  const auto& walk = *ledgeWalk_;
  const bool over = walk.phase == LedgeWalk::Phase::Over;
  const auto& frames = over ? room_->ledge->climbOver : walk.phase == LedgeWalk::Phase::Out ? room_->ledge->climbOut : room_->ledge->walk;
  auto mask = room_->masks.at(static_cast<usize>(player_.mask));
  mask.position = player_.position + maskOffset(over ? MaskPose::ClimbOver : walk.phase == LedgeWalk::Phase::Out ? MaskPose::ClimbOut : MaskPose::Ledge,
                                         static_cast<usize>(walk.frame) % frames.size());
  // He turns to the balcony while he climbs over the rail.
  mask.rotation = !over || walk.frame < 2 ? 0 : walk.frame < 3 ? -45 : -90;
  mask.depth = pose.depth;
  add(mask, 0x40000000);
}

void WalkSession::appendHotelDraws(std::vector<SpriteDraw>& draws) const {
  if (const auto& axe = room_->axeCase) draws.push_back(axe->frames[state_.hotel.axeTaken ? 1 : 0]);
  if (!room_->ledge) return;
  const auto& ledge = *room_->ledge;
  if (const auto steps = state_.hotel.windowSteps) {
    draws.push_back(ledge.sill);
    const auto frame = std::clamp(*steps - 15, 0, static_cast<i32>(ledge.casement.size()) - 1);
    auto casement = ledge.casement[static_cast<usize>(frame)];
    casement.color = static_cast<u32>(std::lround(255 * (1 - 0.1F * static_cast<f32>(frame)))) << 24 | 0xffffff;
    draws.push_back(std::move(casement));
    return;
  }
  if (ledge.shadow) {
    auto shade = ledge.window;
    shade.position += *ledge.shadow;
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
  }
  draws.push_back(ledge.window);
  auto arrow = ledge.arrow;
  arrow.position.x += 3 * gm::cosine(static_cast<f32>(state_.effects.ticks) * 4);
  draws.push_back(std::move(arrow));
}

}
