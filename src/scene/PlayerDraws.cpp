#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Gunfire.hpp"
#include "Mask.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace oh {

void WalkSession::appendPlayerDraws(std::vector<SpriteDraw>& draws) const {
  if (dead() || car_.phase == CarPhase::Departing || hiddenByVan()) return;
  if (room_->rider) {
    appendRiderDraws(draws);
    return;
  }
  if (shield_) {
    appendShieldDraws(draws);
    return;
  }
  if (state_.hospital) {
    appendPatientDraws(draws);
    return;
  }
  if (state_.coma && state_.coma->patient()) {
    appendDreamerDraws(draws);
    return;
  }
  if (ledgeWalk_) {
    appendLedgePlayer(draws);
    return;
  }
  const auto slot = weaponSlot(throwsKnife_ ? WeaponKind::ThrowingKnife : inventory_.weapon);
  const auto append = [&](SpriteDraw pose, f32 direction, f32 scaleY, u32 shadow = 0x80000000) {
    pose.position = position_;
    pose.rotation = direction;
    pose.scale.y = scaleY;
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = shadow;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  // The mask turns with the body around the same point, so its offset moves the origin of the sprite.
  const auto appendMasked = [&](const SpriteDraw& pose, MaskPose maskPose, usize frame, f32 scaleY) {
    append(pose, facing_, scaleY);
    if (!masked_) return;
    auto mask = room_->masks.at(static_cast<usize>(mask_));
    mask.origin -= maskOffset(maskPose, frame);
    mask.depth = pose.depth;
    append(std::move(mask), facing_, scaleY, 0x40000000);
  };
  if (climb_ || state_.hatch.opening) {
    const auto& frames = climb_ ? room_->hatch->climb : room_->hatch->open;
    const auto frame = std::min(static_cast<usize>(climb_ ? climb_->frame : *state_.hatch.opening), frames.size() - 1);
    appendMasked(frames[frame], !climb_ ? MaskPose::Still : room_->hatch->down ? MaskPose::ClimbDown : MaskPose::ClimbUp, frame, 1);
    return;
  }
  if (finishesBiker()) {
    const auto& frames = room_->biker->finish;
    const auto frame = std::min(static_cast<usize>(state_.biker->frame), frames.size() - 1);
    appendMasked(frames[frame], MaskPose::BikerFinish, frame, 1);
    return;
  }
  if (hiddenInHall()) {
    const bool chokes = state_.hall->phase == HallPhase::Choke;
    const auto& frames = chokes ? room_->hall->choke : room_->hall->bash;
    const auto frame = std::min(static_cast<usize>(state_.hall->guard.frame), frames.size() - 1);
    appendLight(draws, position_, room_->body.front().depth, 0);
    appendMasked(frames[frame], chokes ? MaskPose::Choke : MaskPose::FistExecution, frame, 1);
    return;
  }
  if (state_.hall && state_.hall->phase == HallPhase::Call) {
    const auto& call = room_->hall->call;
    const auto frame = std::min(static_cast<usize>(static_cast<f32>(state_.hall->callSteps) * 0.15F), call.size() - 1);
    append(room_->legs.front(), strideDirection_, 1);
    appendMasked(call[frame], MaskPose::Walk, frame, scaleY_);
    return;
  }
  if (state_.telephone.call) {
    const auto& call = room_->telephone->call;
    const auto frame = std::min(static_cast<usize>(static_cast<f32>(*state_.telephone.call) * 0.15F), call.size() - 1);
    append(room_->legs.front(), strideDirection_, 1);
    appendMasked(call[frame], MaskPose::Walk, frame, scaleY_);
    return;
  }
  if (stranglesPrisoner()) {
    const auto& frames = room_->prison->strangle;
    const auto frame = std::min(static_cast<usize>(state_.prison->frame), frames.size() - 1);
    appendMasked(frames[frame], MaskPose::Strangle, frame, 1);
    return;
  }
  if (state_.prison && state_.prison->unlocking) {
    const auto& frames = room_->prison->unlock;
    const auto frame = std::min(static_cast<usize>(*state_.prison->unlocking), frames.size() - 1);
    append(room_->legs.front(), strideDirection_, 1);
    appendMasked(frames[frame], MaskPose::Still, frame, 1);
    return;
  }
  if (state_.wardrobe && state_.wardrobe->tearing) {
    const auto& frames = room_->wardrobe->tape->tear;
    auto pose = frames[std::min(static_cast<usize>(*state_.wardrobe->tearing), frames.size() - 1)];
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
    return;
  }
  if (finishesProducer()) {
    const auto& frames = room_->producer->finish;
    const auto frame = std::min(static_cast<usize>(state_.producer->frame), frames.size() - 1);
    appendMasked(frames[frame], MaskPose::ProducerFinish, frame, 1);
    return;
  }
  if (finishesOwner()) {
    const auto& frames = room_->owner->finish;
    const auto frame = std::min(static_cast<usize>(state_.owner->frame), frames.size() - 1);
    appendMasked(frames[frame], MaskPose::OwnerFinish, frame, 1);
    return;
  }
  if (depositingBriefcase()) {
    const auto frame = static_cast<usize>(1 + state_.alley->ticks / 2);
    appendMasked(room_->dumpster->depositFrames[frame], MaskPose::Walk, frame, 1);
    return;
  }
  if (vomitFrame_) {
    const auto& frames = room_->dumpster->vomitFrames;
    append(frames[std::min(static_cast<usize>(*vomitFrame_), frames.size() - 1)], facing_, 1);
    if (*vomitFrame_ < 3 && masked_) {
      // The player pulls the mask off with the frames of putting it on in reverse.
      const auto& covers = maskCovers();
      auto cover = covers.at(static_cast<usize>(3 - *vomitFrame_));
      cover.position = position_;
      cover.rotation = facing_;
      cover.depth = frames.front().depth;
      draws.push_back(std::move(cover));
    }
    return;
  }
  if (execution_ && execution_->style != ExecutionStyle::Finish) {
    const bool throat = execution_->style == ExecutionStyle::Throat;
    const auto& frames = throat ? room_->throat : room_->snap;
    const auto frame = std::min(static_cast<usize>(execution_->frame), frames.size() - 1);
    appendMasked(frames[frame], throat ? MaskPose::Throat : MaskPose::Snap, frame, 1);
    return;
  }
  if (execution_) {
    const bool hobo = state_.enemies[execution_->target].kind == EnemyKind::Hobo;
    const bool police = state_.enemies[execution_->target].police;
    const auto& executionFrames = police && inventory_.unarmed() ? room_->policeBash :
                                  police && inventory_.weapon == WeaponKind::Drill ? room_->policeDrill : hobo && inventory_.unarmed() ? room_->enemyAssets.hoboBash :
                                  inventory_.briefcase ? room_->bagExecution : room_->executions[slot];
    if (!inventory_.unarmed() && inventory_.weapon != WeaponKind::Knife && inventory_.weapon != WeaponKind::Drill) {
      const auto& frames = room_->enemyAssets.art(hobo ? EnemySprite::HoboGround :
                                                  inventory_.weapon == WeaponKind::BoilingPot ? EnemySprite::GroundScalded :
                                                  inventory_.weapon == WeaponKind::Cue ? EnemySprite::GroundPierced :
                                                  inventory_.weapon == WeaponKind::Axe ? EnemySprite::Hewn :
                                                  inventory_.weapon == WeaponKind::BrokenCue ? EnemySprite::GroundImpaled :
                                                  police ? EnemySprite::PoliceBluntKill : EnemySprite::BluntKill).frames;
      auto bottom = frames[std::min(static_cast<usize>(execution_->hurt), frames.size() - 1)];
      bottom.depth = executionFrames.front().depth;
      append(std::move(bottom), facing_, 1);
    }
    const auto frame = static_cast<usize>(execution_->frame);
    // The bag and the bat against the hobo have no positions of their own in the source.
    const auto pose = inventory_.unarmed() ? MaskPose::FistExecution :
                      inventory_.weapon == WeaponKind::Knife ? MaskPose::KnifeExecution :
                      inventory_.weapon == WeaponKind::Drill ? MaskPose::DrillExecution :
                      inventory_.weapon == WeaponKind::BoilingPot ? MaskPose::PotExecution :
                      inventory_.weapon == WeaponKind::BrokenCue ? MaskPose::SplinterExecution :
                      hobo || inventory_.briefcase ? MaskPose::Walk : MaskPose::BluntExecution;
    appendMasked(executionFrames[std::min(frame, executionFrames.size() - 1)], pose, frame, 1);
    return;
  }
  appendLight(draws, position_, room_->body.front().depth, 0, muzzleLight_);
  if (wearsGown()) {
    // The gown has fewer pictures of a stride.
    const auto& gown = *room_->wardrobe;
    const auto share = stride_ / static_cast<f32>(room_->legs.size());
    const auto pick = [&](const std::vector<SpriteDraw>& frames) {
      return frames[static_cast<usize>(share * static_cast<f32>(frames.size())) % frames.size()];
    };
    append(pick(gown.legs), strideDirection_, 1);
    append(pick(gown.gown), facing_, scaleY_);
    return;
  }
  if (appendBalconyPlayer(draws, append, appendMasked)) return;
  append(room_->legs[static_cast<usize>(stride_)], strideDirection_, 1);
  if (maskSlip_) {
    const auto frame = static_cast<usize>(*maskSlip_);
    append(room_->maskSlip[std::min(frame, room_->maskSlip.size() - 1)], facing_, scaleY_);
    const auto& covers = maskCovers();
    auto cover = covers[std::min(frame, covers.size() - 1)];
    cover.position = position_;
    cover.rotation = facing_;
    cover.scale.y = scaleY_;
    cover.depth = room_->body.front().depth;
    draws.push_back(std::move(cover));
    return;
  }
  if (state_.story && state_.story->onPhone) {
    const auto& call = room_->home->call;
    append(call[std::min(static_cast<usize>(static_cast<f32>(state_.story->phoneSteps) * 0.15F), call.size() - 1)], facing_, scaleY_);
    return;
  }
  const bool secondBarrel = inventory_.weapon == WeaponKind::DoubleBarrel && inventory_.ammo != 1;
  const auto& attacks = inventory_.briefcase ? room_->bagAttack : secondBarrel ? room_->secondBarrel : room_->attacks[slot];
  const auto& walks = carriesGirl() ? room_->producer->carry :
                      car_.phase == CarPhase::Boarding ? room_->body :
                      inventory_.briefcase ? room_->bagWalk :
                      inventory_.lastGun ? room_->lastGun->walk :
                      slot == 0 ? room_->body : room_->armedWalks[slot];
  const auto& frames = attacking_ ? attacks : walks;
  const auto frame = attacking_ ? static_cast<usize>(attackFrame_) : static_cast<usize>(stride_ * 0.5F);
  const auto attack = inventory_.briefcase ? MaskPose::Walk : throwsKnife_ ? MaskPose::KnifeThrow : inventory_.weapon == WeaponKind::None ? MaskPose::Punch :
                      inventory_.weapon == WeaponKind::Knife ? MaskPose::Stab :
                      inventory_.weapon == WeaponKind::Uzi || inventory_.weapon == WeaponKind::SilencedUzi ? MaskPose::Aim :
                      !enemiesUse(inventory_.weapon) && inventory_.weapon != WeaponKind::Crowbar && inventory_.weapon != WeaponKind::NightStick ? MaskPose::Walk :
                      inventory_.weapon == WeaponKind::Rifle ? MaskPose::Burst :
                      inventory_.weapon == WeaponKind::Pistol ? MaskPose::Aim :
                      isGun(inventory_.weapon) ? MaskPose::Shoot : MaskPose::Swing;
  const bool holdsKnife = !attacking_ && inventory_.weapon == WeaponKind::ThrowingKnife;
  appendMasked(frames[frame % frames.size()], attacking_ ? attack : holdsKnife ? MaskPose::KnifeWalk : MaskPose::Walk, frame % frames.size(), scaleY_);
  if (!holdsKnife) return;
  // scrInitThrowPos: the knife moves with the hand.
  constexpr std::array<f32, 8> back{6, 7, 8, 7, 6, 5, 4, 5};
  const auto step = frame % back.size();
  auto knife = room_->heldKnife;
  knife.position = position_ + back[step] * directionVector(facing_) + 8.0F * directionVector(facing_ - 90);
  knife.rotation = facing_ + 20 * std::cos(glm::radians(45 * static_cast<f32>(step)));
  draws.push_back(std::move(knife));
}

}
