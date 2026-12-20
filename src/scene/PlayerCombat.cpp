#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Gunfire.hpp"
#include "Mask.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <fmt/format.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace oh {
namespace {

struct AttackTiming {
  i32 firstFrame;
  f32 frameSpeed;
  i32 reload;
};

// scrPlayerShoot: punch, rifle, shotgun, club, pipe, bat, knife, double-barrelled shotgun, pistol, two submachine guns, two cues, axe, night stick, crowbar, drill, pan, two pots,
// the silenced Uzi, trophy and throwing knife.
constexpr AttackTiming bagTiming{1, 0.5F, 20};

// What Rami makes of a number of shots, from scrPatchAmmo_ExtraPerk.
i32 moreAmmo(i32 ammo) {
  return static_cast<i32>(std::ceil(static_cast<f32>(ammo) * 1.33F));
}
// The frame of the execution in which the water comes out of the pot.
constexpr f32 pourFrame = 4;
constexpr std::array<AttackTiming, weaponSlots> attackTimings{{
    {0, 0.5F, 20}, {0, 0.5F, 2}, {0, 0.5F, 30}, {1, 0.7F, 19}, {1, 0.7F, 22}, {1, 0.7F, 25}, {0, 1, 10}, {0, 0.5F, 8}, {0, 0.5F, 10}, {0, 1, 1}, {0, 1, 2}, {1, 0.7F, 20}, {1, 0.7F, 20}, {1, 0.35F, 30}, {1, 0.7F, 15}, {1, 0.5F, 20}, {1, 0.5F, 20}, {1, 0.5F, 20}, {1, 0.5F, 25}, {1, 0.5F, 25}, {0, 1, 2}, {0, 0.5F, 20}, {1, 0.5F, 20}
}};

}

void WalkSession::stepLock(const WalkInput& input) {
  if (lock_ && !(state_.hall ? hallTarget(*lock_).has_value() : lockTarget(state_.enemies[*lock_]))) {
    lock_.reset();
    state_.sounds.push_back(Sound::Release);
  }
  if (!input.lockPressed || shield_) return;
  if (lock_) {
    lock_.reset();
    state_.sounds.push_back(Sound::Release);
    return;
  }
  if (!input.look) return;
  // The player's mask at twice its size makes it easy to catch somebody. The closest enemy in it counts.
  const auto cursor = position_ + cursorOffset(*input.look);
  const auto reach = collisionShape(room_->playerMask, cursor, 0, glm::vec2(2));
  f32 nearest = std::numeric_limits<f32>::infinity();
  for (usize index = 0; index < state_.enemies.size(); ++index) {
    const auto& enemy = state_.enemies[index];
    if (!lockTarget(enemy)) continue;
    const auto distance = glm::distance(enemy.position, cursor);
    const auto& mask = room_->enemyAssets.art(enemy.sprite()).mask;
    if (distance >= nearest || !overlaps(reach, collisionShape(mask, enemy.position, enemy.direction, {1, enemy.scaleY}))) continue;
    lock_ = index;
    nearest = distance;
  }
  for (usize index = 0; state_.hall && index < hallTargets(); ++index) {
    const auto target = hallTarget(index);
    if (!target || glm::distance(*target, cursor) >= nearest || !overlaps(reach, collisionShape(room_->playerMask, *target))) continue;
    lock_ = index;
    nearest = glm::distance(*target, cursor);
  }
  if (lock_) state_.sounds.push_back(Sound::Lock);
}

void WalkSession::stepCombat(const WalkInput& input) {
  constexpr i32 dropHoldSteps = 20;
  if (room_->rider) {
    stepRider(input);
    return;
  }
  // The revolver is only for the old man.
  if (inventory_.lastGun) return;
  if (execution_) {
    stepExecution(input.attackPressed);
    return;
  }
  if (reload_ > 0) --reload_;
  if (input.attackPressed && openWindow()) return;
  if ((input.attackPressed || input.secondaryPressed || input.executePressed) && unlockCell()) return;
  if (input.attackPressed) takeKeys();
  if ((input.attackHeld || input.attackPressed) && tryDepositBriefcase()) return;
  // scrPlayerPickUp looks for a letter before anything else, with any weapon in the hands.
  if (input.secondaryReleased && secondaryHold_ < dropHoldSteps && (takeLetter() || takeMask() || takeClub() || takeKeys())) {
    secondaryHold_ = 0;
    return;
  }
  if (input.secondaryPressed) pickUpBriefcase();
  if (!inventory_.briefcase) {
    if (input.secondaryReleased) {
      if (secondaryHold_ < dropHoldSteps && reload_ == 0) changeWeapon(false);
      secondaryHold_ = 0;
    } else if (input.secondaryHeld) {
      if (secondaryHold_ < dropHoldSteps) ++secondaryHold_;
      if (secondaryHold_ == dropHoldSteps && reload_ == 0) {
        changeWeapon(true);
        ++secondaryHold_; // Suppress a second interaction until the button is released.
      }
    } else {
      secondaryHold_ = 0;
    }
  }
  if (input.executePressed) {
    startExecution();
    if (execution_ || shield_) return;
  }

  const auto slot = weaponSlot(throwsKnife_ ? WeaponKind::ThrowingKnife : inventory_.weapon);
  const auto& timing = inventory_.briefcase ? bagTiming : attackTimings[slot];
  const auto& frames = inventory_.briefcase ? room_->bagAttack : room_->attacks[slot];
  if (attacking_) {
    attackFrame_ += timing.frameSpeed;
    if (attackFrame_ >= static_cast<f32>(frames.size())) {
      attacking_ = false;
      if (!throwsKnife_) scaleY_ = -scaleY_;
      throwsKnife_ = false;
      if (inventory_.weapon == WeaponKind::BoilingPot) inventory_.weapon = WeaponKind::Pot;
    }
  }
  const auto* const gun = playerGun(inventory_.weapon);
  // A gun fires again only after its animation has ended.
  if ((input.attackHeld || input.attackPressed) && reload_ == 0 && (!gun || (inventory_.ammo > 0 && !attacking_))) {
    attacking_ = true;
    throwsKnife_ = inventory_.weapon == WeaponKind::ThrowingKnife;
    attackFrame_ = static_cast<f32>(timing.firstFrame);
    reload_ = timing.reload;
    if (gun) {
      --inventory_.ammo;
      muzzleLight_ = gun->light;
      if (isLoud(inventory_.weapon)) hearShot(*room_, position_, state_);
      fireGun(*room_, inventory_.weapon, position_, facing_, scaleY_, state_);
    } else if (throwsKnife_) {
      throwKnife(12, 2);
      inventory_ = {};
      scaleY_ = 1;
    } else {
      state_.sounds.push_back(Sound::Swing);
      if (inventory_.weapon == WeaponKind::BoilingPot) pourWater(*room_, position_, facing_, state_);
    }
  }
  // The source tests the two forward contact probes while the attack sprite is active.
  if (attacking_ && !gun && !throwsKnife_) {
    // Every blow breaks a window. Only the water of the pot runs down the glass.
    if (inventory_.weapon != WeaponKind::BoilingPot) {
      const auto ahead = directionVector(facing_);
      const bool light = inventory_.weapon == WeaponKind::Drill || (inventory_.weapon == WeaponKind::None && !strongFists());
      if (breakGlass(*room_, state_, collisionShape(room_->playerMask, position_ + 12.0F * ahead), ahead)) shakeCamera(state_.effects, light ? 2 : 4);
    }
    const auto weapon = playerMelee(*room_, position_, facing_, inventory_, state_, score_, strongFists());
    if (weapon != inventory_.weapon) {
      inventory_.weapon = weapon;
      attacking_ = false;
    }
  }
}

i32 WalkSession::capacity(WeaponKind weapon) const {
  return masked_ && mask_ == ramiMask ? moreAmmo(magazine(weapon)) : magazine(weapon);
}

bool WalkSession::takeLetter() {
  const auto& token = room_->token;
  if (!token || state_.letterTaken || !overlaps(collisionShape(room_->playerMask, position_), token->bounds)) return false;
  state_.letterTaken = true;
  state_.sounds.push_back(Sound::Letter);
  hud_.showFind(letterMessage(token->letter));
  return true;
}

bool WalkSession::takeMask() {
  const auto reaches = [&](const HiddenMask& find, f32 distance) {
    return overlaps(collisionShape(room_->playerMask, position_ + distance * directionVector(facing_)), find.bounds);
  };
  const auto find = std::ranges::find_if(room_->hiddenMasks, [&](const HiddenMask& mask) {
    return !state_.masksTaken.test(static_cast<usize>(mask.mask)) && (mask.body ? reaches(mask, mask.reach) : reaches(mask, 10) || reaches(mask, 0));
  });
  if (find == room_->hiddenMasks.end()) return false;
  state_.masksTaken.set(static_cast<usize>(find->mask));
  state_.sounds.push_back(Sound::Letter);
  hud_.showFind(fmt::format("\"{}\"", maskInfo(find->mask).name));
  return true;
}

void WalkSession::changeWeapon(bool drop) {
  auto next = PlayerInventory{};
  // objWeapon is created only after a moving objWeaponThrow settles.
  const auto pickup = std::ranges::find_if(state_.weapons, [&](const WeaponDrop& weapon) {
    return weapon.speed == 0 && glm::distance(position_, weapon.position) < 32;
  });
  if (pickup != state_.weapons.end()) {
    next = {pickup->kind, pickup->ammo};
    // Rami finds a third more in every gun. In the source the same gun gave more each time that it was thrown.
    if (capacity(next.weapon) > magazine(next.weapon) && !pickup->used) next.ammo = std::min(capacity(next.weapon), moreAmmo(next.ammo));
    score_.pickUp(pickup->kind, pickup->position, pickup->ammo > 0 ? exposureFactor(state_) : 0);
    state_.sounds.push_back(Sound::PickUp);
    state_.weapons.erase(pickup);
  }

  if (inventory_.weapon == WeaponKind::ThrowingKnife && !drop) {
    throwKnife(10, 5);
  } else if (inventory_.weapon != WeaponKind::None) {
    const f32 angle = facing_ + (drop ? 90 : 0);
    auto position = position_;
    const auto delta = directionVector(angle);
    // Advance to the throw origin, stopping at the first solid mask or door.
    for (i32 pixel = 0; pixel < (drop ? 8 : 12); ++pixel) {
      const auto target = position + delta;
      if (!combatLineClear(*room_, state_, position, target)) break;
      position = target;
    }
    const auto direction = angle + std::uniform_real_distribution<f32>(drop ? -20 : -5, drop ? 20 : 5)(state_.random);
    const auto speed = drop ? std::uniform_real_distribution<f32>(1, 3)(state_.random) : 8.0F;
    state_.weapons.push_back(spawnWeaponDrop(inventory_.weapon, position, direction, speed, inventory_.ammo, state_.random));
    state_.weapons.back().used = true;
    // Dropping a weapon to the side is silent.
    if (!drop) state_.sounds.push_back(Sound::Throw);
  }
  inventory_ = next;
  attacking_ = false;
  throwsKnife_ = false;
  // The knives have only pictures for one hand.
  if (next.weapon == WeaponKind::ThrowingKnife) scaleY_ = 1;
}

// objThrowingWeapon starts in the right hand. It flies faster than other weapons and bounces less.
void WalkSession::throwKnife(f32 speed, f32 spread) {
  auto position = position_;
  const auto delta = directionVector(facing_ - 35);
  for (i32 pixel = 0; pixel < 12; ++pixel) {
    const auto target = position + delta;
    if (!combatLineClear(*room_, state_, position, target)) break;
    position = target;
  }
  const auto direction = facing_ + std::uniform_real_distribution<f32>(-spread, spread)(state_.random);
  state_.weapons.push_back(spawnWeaponDrop(inventory_.weapon, position, direction, speed, 0, state_.random));
  state_.weapons.back().used = true;
  state_.sounds.push_back(Sound::Throw);
}

void WalkSession::steamPots() {
  const auto steam = [&](glm::vec2 position) {
    if (chance(state_.effects, 5)) addSteam(state_.effects, position);
  };
  if (inventory_.weapon == WeaponKind::BoilingPot && !execution_ && !death_) {
    steam(position_ + 11.0F * directionVector(facing_ - 33 * scaleY_));
  }
  for (const auto& weapon : state_.weapons) {
    if (weapon.kind == WeaponKind::BoilingPot && weapon.speed == 0) steam(weapon.position + 3.0F * directionVector(weapon.angle));
  }
}

void WalkSession::startExecution() {
  if (!room_->rider && cutThroatOfEnemy()) return;
  const auto playerShape = collisionShape(room_->playerMask, position_);
  for (usize index = 0; index < state_.enemies.size(); ++index) {
    auto& enemy = state_.enemies[index];
    if (!enemy.active || !enemy.knockedOut || enemy.executing) continue;
    const bool hobo = enemy.kind == EnemyKind::Hobo;
    if (hobo ? !(inventory_.unarmed() || inventory_.weapon == WeaponKind::Bat) : reload_ > 0) continue;
    const auto shape = collisionShape(room_->enemyAssets.art(enemy.sprite()).mask,
                                      enemy.position, enemy.direction, glm::vec2(hobo ? 2 : 3));
    if (!overlaps(playerShape, shape) || !combatLineClear(*room_, state_, position_, enemy.position)) continue;
    // The police are no use as a shield. The source does nothing at all then, so the man would only get up again.
    if (oneHanded(inventory_.weapon) && inventory_.ammo > 0 && !hobo && !enemy.police) {
      takeShield(index);
      return;
    }
    // Nobody can be finished off with a gun. scrKillShield lets go of it and uses the fists.
    if (isGun(inventory_.weapon)) {
      letGoOfWeapon(1);
    }
    // The execution object takes the knocked-out instance's position and angle.
    auto previous = position_;
    position_ = enemy.position;
    facing_ = enemy.direction;
    velocity_ = {0, 0};
    attacking_ = false;
    secondaryHold_ = 0;
    enemy.executing = true;
    if (room_->rider) {
      constexpr std::array blows{WeaponKind::Axe, WeaponKind::Bat, WeaponKind::Knife};
      execution_ = Execution{.target = index, .frame = 0, .previousPosition = previous,
                             .blow = blows[std::uniform_int_distribution<usize>(0, blows.size() - 1)(state_.random)]};
      return;
    }
    const bool punch = inventory_.unarmed();
    execution_ = Execution{index, punch ? 3.0F : 0.0F, 0, 0,
                           punch && !strongFists() ? std::uniform_int_distribution<i32>(1, 4)(state_.random) : 0, previous};
    if (inventory_.weapon == WeaponKind::Drill) state_.sounds.push_back(Sound::Drill);
    if (enemy.police) dropHat(state_.effects, false, position_ + 22.0F * directionVector(facing_), facing_);
    return;
  }
  if (!room_->rider) snapNeckOfCrawler();
}

void WalkSession::stepExecution(bool attackPressed) {
  auto& execution = *execution_;
  // The biker uses his boot, his cleaver or a knife like these weapons.
  const auto held = room_->rider ? PlayerInventory{.weapon = execution.blow} : inventory_;
  const bool ambush = execution.style != ExecutionStyle::Finish;
  bool finished = false;
  if (ambush) {
    finished = stepAmbush();
  } else if (held.unarmed()) {
    // objEnemyBash waits at frame 3 for each new left mouse press.
    if (execution.frame < 3) execution.frame = std::min(3.0F, execution.frame + 0.25F);
    else if (attackPressed) {
      shakeCamera(state_.effects, execution.punches == 0 ? 5 : 3);
      state_.sounds.push_back(Sound::WeaponHit);
      if (execution.punches == 0) {
        finished = true;
        state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::Punch});
        addBloodPool(state_.effects, position_ + glm::vec2(20, 24) * directionVector(facing_));
      } else {
        --execution.punches;
        execution.frame = 0;
      }
    }
  } else if (held.weapon == WeaponKind::Knife) {
    if (execution.frame < 4 && execution.frame + 0.15F >= 4) {
      cutThroat(state_.effects, position_, facing_);
      state_.sounds.insert(state_.sounds.end(), {Sound::Cut, Sound::Hit});
    }
    execution.frame += 0.15F;
    finished = execution.frame >= 7;
    if (finished) addBloodPool(state_.effects, position_ + directionVector(facing_) * 24.0F);
  } else if (held.weapon == WeaponKind::Drill) {
    const auto head = position_ + directionVector(facing_) * 24.0F;
    execution.frame += 0.2F;
    if (execution.frame > 3 && execution.frame < 17) drillBody(state_.effects, head, facing_, execution.frame < 4);
    finished = execution.frame >= 19;
    if (finished) addBloodPool(state_.effects, head);
  } else if (held.weapon == WeaponKind::BoilingPot) {
    const auto face = position_ + directionVector(facing_) * 20.0F;
    if (execution.frame < pourFrame && execution.frame + 0.15F >= pourFrame) {
      state_.sounds.push_back(Sound::Scald);
      addWaterPool(state_.effects, face);
      for (i32 index = 0; index < 4; ++index) addSteam(state_.effects, face);
    }
    execution.frame += 0.15F;
    if (execution.frame >= pourFrame) {
      if (chance(state_.effects, 3)) addSteam(state_.effects, face);
      execution.hurt = execution.hurt < 13 ? execution.hurt + 0.2F : 6;
    }
    finished = execution.frame >= 13;
  } else if (held.weapon == WeaponKind::Cue || held.weapon == WeaponKind::BrokenCue || held.weapon == WeaponKind::Axe) {
    const bool whole = held.weapon != WeaponKind::BrokenCue;
    const auto stab = whole ? 5.0F : 16.0F;
    const auto before = execution.frame;
    execution.frame += 0.15F;
    if (before < stab && execution.frame >= stab) {
      pierceBody(state_.effects, position_ + (whole ? 24.0F * directionVector(facing_) : 13.0F * directionVector(facing_ - 5)), 3);
      shakeCamera(state_.effects, held.weapon == WeaponKind::Axe ? 8 : whole ? 5 : 2);
      state_.sounds.insert(state_.sounds.end(), {Sound::Cut, Sound::Hit});
      if (whole) state_.sounds.push_back(Sound::Punch);
    }
    execution.hurt = whole ? std::clamp(1 + (execution.frame - stab) * (0.2F / 0.15F), 0.0F, 3.0F) : std::min(execution.frame, 15.0F);
    if (whole && execution.frame < stab) execution.hurt = 0;
    finished = execution.frame >= (whole ? 8 : 19);
    if (finished) addBloodPool(state_.effects, position_ + directionVector(facing_) * 24.0F);
  } else {
    // objPHoboBlunt needs one swing. objPBluntKill uses three.
    const i32 lastHurt = state_.enemies[execution.target].kind == EnemyKind::Hobo ? 4 : 11;
    if (execution.frame == 0 && execution.hurt == static_cast<f32>(execution.targetHurt) && attackPressed) {
      const bool once = strongFists() && lastHurt == 11;
      execution.targetHurt = once ? lastHurt : std::min(lastHurt, execution.targetHurt + 4);
      execution.hurt = once ? 8 : execution.hurt + 1;
      execution.frame = 7;
      bluntExecutionHit(state_.effects, position_, facing_, execution.targetHurt == lastHurt);
      state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::Punch});
    }
    execution.hurt = std::min(static_cast<f32>(execution.targetHurt), execution.hurt + 0.25F);
    execution.frame = std::max(0.0F, execution.frame - 0.5F);
    finished = execution.hurt == static_cast<f32>(lastHurt) && execution.frame == 0;
    if (finished) addBloodPool(state_.effects, position_ + directionVector(facing_) * 11.0F);
  }
  if (!finished) return;

  if (!ambush) finishEnemy(state_.enemies[execution.target], held, state_, score_);
  // The cleaver and the boot have pictures of their own, and the last one shows the body.
  if (auto& victim = state_.enemies[execution.target]; room_->rider && execution.blow != WeaponKind::Knife) {
    victim.frame = static_cast<f32>(room_->enemyAssets.art(victim.sprite()).frames.size() - 1);
  }
  // GMX creates a new player after an execution.
  wounds_ = 0;
  // objPHoboBash and objPHoboBlunt set alarm 2 of the new player.
  if (!ambush && state_.enemies[execution.target].kind == EnemyKind::Hobo) sicknessDelay_ = inventory_.unarmed() ? 180 : 160;
  if (!ambush) {
    const bool blunt = !held.unarmed() && held.weapon != WeaponKind::Knife && held.weapon != WeaponKind::BoilingPot &&
                       held.weapon != WeaponKind::Cue && held.weapon != WeaponKind::BrokenCue && held.weapon != WeaponKind::Drill;
    reload_ = blunt ? 10 : 30;
    if (inventory_.weapon == WeaponKind::BoilingPot) inventory_.weapon = WeaponKind::Pot;
    else if (inventory_.weapon == WeaponKind::Cue) inventory_.weapon = WeaponKind::BrokenCue;
    else if (inventory_.weapon == WeaponKind::BrokenCue) inventory_.weapon = WeaponKind::None;
  }
  // Restore a legal standing position if the execution was next to a wall.
  if (!placeFree(position_)) {
    const auto away = -directionVector(facing_);
    for (i32 pixel = 1; pixel <= 16; ++pixel) {
      const auto target = position_ + away * static_cast<f32>(pixel);
      if (placeFree(target)) {
        position_ = target;
        break;
      }
    }
    if (!placeFree(position_)) position_ = execution.previousPosition;
  }
  // A victim can lie behind a gap that is too narrow for the player. He goes back, or he could never leave that place again.
  const auto open = [&](glm::vec2 from, glm::vec2 to) {
    const auto steps = static_cast<i32>(std::ceil(glm::distance(from, to)));
    for (i32 step = 0; step < steps; ++step) {
      // glm::mix would round a coordinate that stays the same, and a body that touches a wall would be in it.
      if (!placeFree(from + (to - from) * (static_cast<f32>(step) / static_cast<f32>(steps)))) return false;
    }
    return true;
  };
  const auto past = [&](glm::vec2 corner) { return open(position_, corner) && open(corner, execution.previousPosition); };
  const auto& before = execution.previousPosition;
  if (!open(position_, before) && !past({position_.x, before.y}) && !past({before.x, position_.y})) position_ = before;
  execution_.reset();
}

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
