#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Gunfire.hpp"
#include "Mask.hpp"
#include "WornMask.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace oh {
namespace {

const SpriteDraw& at(const std::vector<SpriteDraw>& frames, usize frame) { return frames[std::min(frame, frames.size() - 1)]; }

}

void WalkSession::appendPlayerDraws(std::vector<SpriteDraw>& draws) const {
  if (dead() || car_.phase == CarPhase::Departing) return;
  for (const auto& scene : state_.scenes) {
    if (const auto pose = scene->playerPose(sceneFacts())) {
      appendPose(draws, *pose);
      return;
    }
  }
  // These have pictures of their own for him.
  if (room_->rider) appendRiderDraws(draws);
  else if (player_.shield) appendShieldDraws(draws);
  else if (state_.coma && state_.coma->patient()) appendDreamerDraws(draws);
  else if (ledgeWalk_) appendLedgePlayer(draws);
  else appendPose(draws, playerPose());
}

void WalkSession::appendPose(std::vector<SpriteDraw>& draws, const PlayerPose& pose) const {
  if (pose.light) appendLight(draws, state_.effects, player_.position, pose.lightDepth.value_or(room_->body.front().depth), 0, *pose.light);
  for (const auto& part : pose.parts) {
    auto sprite = *part.sprite;
    if (!part.placed) {
      sprite.position = part.place.value_or(player_.position);
      sprite.rotation = part.direction;
      sprite.scale.y = part.side;
    }
    // The mask turns with the body around the same point, so its offset moves the origin of the sprite.
    sprite.origin -= part.head;
    sprite.depth = part.depth.value_or(sprite.depth);
    if (part.shadow) {
      auto shade = sprite;
      shade.position += glm::vec2(1, 1);
      shade.color = *part.shadow;
      draws.push_back(std::move(shade));
    }
    draws.push_back(std::move(sprite));
  }
}

PlayerPose WalkSession::playerPose() const {
  if (auto pose = scenePose()) return *std::move(pose);
  if (player_.execution) return executionPose();
  PlayerPose pose{.parts = {}, .light = player_.muzzleLight};
  if (wearsGown()) addGown(pose);
  else if (!addBalconyPose(pose)) addWalk(pose);
  return pose;
}

// The scenes that show the player themselves, in the order in which one of them wins.
std::optional<PlayerPose> WalkSession::scenePose() const {
  PlayerPose pose;
  if (climb_) {
    play(pose, *room_, player_, room_->hatch->climb, climb_->frame, room_->hatch->down ? MaskPose::ClimbDown : MaskPose::ClimbUp);
  } else if (state_.hatch.opening) {
    play(pose, *room_, player_, room_->hatch->open, *state_.hatch.opening, MaskPose::Still);
  } else if (finishesBiker()) {
    play(pose, *room_, player_, room_->biker->finish, state_.biker->frame, MaskPose::BikerFinish);
  } else if (hiddenInHall()) {
    const bool chokes = state_.hall->phase == HallPhase::Choke;
    pose.light = 0;
    play(pose, *room_, player_, chokes ? room_->hall->choke : room_->hall->bash, state_.hall->guard.frame, chokes ? MaskPose::Choke : MaskPose::FistExecution);
  } else if (state_.hall && state_.hall->phase == HallPhase::Call) {
    call(pose, *room_, player_, room_->hall->call, state_.hall->callSteps);
  } else if (state_.telephone.call) {
    call(pose, *room_, player_, room_->telephone->call, *state_.telephone.call);
  } else if (stranglesPrisoner()) {
    play(pose, *room_, player_, room_->prison->strangle, state_.prison->frame, MaskPose::Strangle);
  } else if (state_.prison && state_.prison->unlocking) {
    addStandingLegs(pose, *room_, player_);
    play(pose, *room_, player_, room_->prison->unlock, *state_.prison->unlocking, MaskPose::Still);
  } else if (state_.wardrobe && state_.wardrobe->tearing) {
    pose.parts.push_back({.sprite = &at(room_->wardrobe->tape->tear, static_cast<usize>(*state_.wardrobe->tearing)), .placed = true});
  } else if (finishesProducer()) {
    play(pose, *room_, player_, room_->producer->finish, state_.producer->frame, MaskPose::ProducerFinish);
  } else if (finishesOwner()) {
    play(pose, *room_, player_, room_->owner->finish, state_.owner->frame, MaskPose::OwnerFinish);
  } else {
    return std::nullopt;
  }
  return pose;
}

PlayerPose WalkSession::executionPose() const {
  PlayerPose pose;
  if (player_.execution->style != Player::ExecutionStyle::Finish) {
    const bool throat = player_.execution->style == Player::ExecutionStyle::Throat;
    const auto& frames = throat ? room_->throat : room_->snap;
    const auto frame = std::min(static_cast<usize>(player_.execution->frame), frames.size() - 1);
    addMasked(pose, *room_, player_, frames[frame], throat ? MaskPose::Throat : MaskPose::Snap, frame);
    return pose;
  }
  const auto weapon = player_.inventory.weapon;
  const bool hobo = state_.enemies[player_.execution->target].kind == EnemyKind::Hobo;
  const bool police = state_.enemies[player_.execution->target].police;
  const auto& frames = police && player_.inventory.unarmed() ? room_->policeBash :
                       police && weapon == WeaponKind::Drill ? room_->policeDrill :
                       hobo && player_.inventory.unarmed() ? room_->enemyAssets.hoboBash :
                       player_.inventory.briefcase ? room_->bagExecution : room_->executions[weaponSlot(player_.throwsKnife ? WeaponKind::ThrowingKnife : weapon)];
  if (!player_.inventory.unarmed() && weapon != WeaponKind::Knife && weapon != WeaponKind::Drill) {
    // The victim lies below him, in a picture of its own.
    const auto& victim = room_->enemyAssets.art(hobo ? EnemySprite::HoboGround :
                                                weapon == WeaponKind::BoilingPot ? EnemySprite::GroundScalded :
                                                weapon == WeaponKind::Cue ? EnemySprite::GroundPierced :
                                                weapon == WeaponKind::Axe ? EnemySprite::Hewn :
                                                weapon == WeaponKind::BrokenCue ? EnemySprite::GroundImpaled :
                                                police ? EnemySprite::PoliceBluntKill : EnemySprite::BluntKill).frames;
    pose.parts.push_back({.sprite = &at(victim, static_cast<usize>(player_.execution->hurt)), .direction = player_.facing, .depth = frames.front().depth});
  }
  // The bag and the bat against the hobo have no positions of their own in the source.
  const auto maskPose = player_.inventory.unarmed() ? MaskPose::FistExecution :
                        weapon == WeaponKind::Knife ? MaskPose::KnifeExecution :
                        weapon == WeaponKind::Drill ? MaskPose::DrillExecution :
                        weapon == WeaponKind::BoilingPot ? MaskPose::PotExecution :
                        weapon == WeaponKind::BrokenCue ? MaskPose::SplinterExecution :
                        hobo || player_.inventory.briefcase ? MaskPose::Walk : MaskPose::BluntExecution;
  const auto frame = static_cast<usize>(player_.execution->frame);
  addMasked(pose, *room_, player_, at(frames, frame), maskPose, frame);
  return pose;
}

void WalkSession::addGown(PlayerPose& pose) const {
  // The gown has fewer pictures of a stride.
  const auto& gown = *room_->wardrobe;
  const auto share = player_.stride / static_cast<f32>(room_->legs.size());
  const auto pick = [&](const std::vector<SpriteDraw>& frames) {
    return &frames[static_cast<usize>(share * static_cast<f32>(frames.size())) % frames.size()];
  };
  pose.parts.push_back({.sprite = pick(gown.legs), .direction = player_.strideDirection});
  pose.parts.push_back({.sprite = pick(gown.gown), .direction = player_.facing, .side = player_.scaleY});
}

void WalkSession::addWalk(PlayerPose& pose) const {
  pose.parts.push_back({.sprite = &room_->legs[static_cast<usize>(player_.stride)], .direction = player_.strideDirection});
  if (player_.maskSlip) {
    const auto frame = static_cast<usize>(*player_.maskSlip);
    pose.parts.push_back({.sprite = &at(room_->maskSlip, frame), .direction = player_.facing, .side = player_.scaleY});
    pose.parts.push_back({.sprite = &at(maskCovers(player_, *room_), frame), .direction = player_.facing, .side = player_.scaleY, .depth = room_->body.front().depth, .shadow = std::nullopt});
    return;
  }
  if (state_.story && state_.story->onPhone) {
    pose.parts.push_back({.sprite = &at(room_->home->call, callFrame(state_.story->phoneSteps)), .direction = player_.facing, .side = player_.scaleY});
    return;
  }
  const bool holdsKnife = !player_.attacking && player_.inventory.weapon == WeaponKind::ThrowingKnife;
  const auto& frames = player_.attacking ? attackFrames() : walkFrames();
  const auto frame = static_cast<usize>(player_.attacking ? player_.attackFrame : player_.stride * 0.5F);
  addMasked(pose, *room_, player_, frames[frame % frames.size()], player_.attacking ? attackMaskPose() : holdsKnife ? MaskPose::KnifeWalk : MaskPose::Walk, frame % frames.size(), player_.scaleY);
  if (!holdsKnife) return;
  // scrInitThrowPos: the knife moves with the hand.
  constexpr std::array<f32, 8> back{6, 7, 8, 7, 6, 5, 4, 5};
  const auto step = frame % back.size();
  pose.parts.push_back({.sprite = &room_->heldKnife, .direction = player_.facing + 20 * std::cos(glm::radians(45 * static_cast<f32>(step))),
                        .place = player_.position + back[step] * directionVector(player_.facing) + 8.0F * directionVector(player_.facing - 90), .shadow = std::nullopt});
}

const std::vector<SpriteDraw>& WalkSession::attackFrames() const {
  if (player_.inventory.briefcase) return room_->bagAttack;
  const bool secondBarrel = player_.inventory.weapon == WeaponKind::DoubleBarrel && player_.inventory.ammo != 1;
  return secondBarrel ? room_->secondBarrel : room_->attacks[weaponSlot(player_.throwsKnife ? WeaponKind::ThrowingKnife : player_.inventory.weapon)];
}

const std::vector<SpriteDraw>& WalkSession::walkFrames() const {
  if (carriesGirl()) return room_->producer->carry;
  if (car_.phase == CarPhase::Boarding) return room_->body;
  if (player_.inventory.briefcase) return room_->bagWalk;
  if (player_.inventory.lastGun) return room_->lastGun->walk;
  const auto slot = weaponSlot(player_.throwsKnife ? WeaponKind::ThrowingKnife : player_.inventory.weapon);
  return slot == 0 ? room_->body : room_->armedWalks[slot];
}

MaskPose WalkSession::attackMaskPose() const {
  const auto weapon = player_.inventory.weapon;
  if (player_.inventory.briefcase) return MaskPose::Walk;
  if (player_.throwsKnife) return MaskPose::KnifeThrow;
  if (weapon == WeaponKind::None) return MaskPose::Punch;
  if (weapon == WeaponKind::Knife) return MaskPose::Stab;
  if (weapon == WeaponKind::Uzi || weapon == WeaponKind::SilencedUzi) return MaskPose::Aim;
  if (!enemiesUse(weapon) && weapon != WeaponKind::Crowbar && weapon != WeaponKind::NightStick) return MaskPose::Walk;
  if (weapon == WeaponKind::Rifle) return MaskPose::Burst;
  if (weapon == WeaponKind::Pistol) return MaskPose::Aim;
  return isGun(weapon) ? MaskPose::Shoot : MaskPose::Swing;
}

}
