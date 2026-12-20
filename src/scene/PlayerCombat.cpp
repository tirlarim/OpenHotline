#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Gunfire.hpp"
#include "Mask.hpp"
#include "PlayerMovement.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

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
  if (player_.lock && !(state_.hall ? hallTarget(*player_.lock).has_value() : lockTarget(state_.enemies[*player_.lock]))) {
    player_.lock.reset();
    state_.sounds.push_back(Sound::Release);
  }
  if (!input.lockPressed || player_.shield) return;
  if (player_.lock) {
    player_.lock.reset();
    state_.sounds.push_back(Sound::Release);
    return;
  }
  if (!input.look) return;
  // The player's mask at twice its size makes it easy to catch somebody. The closest enemy in it counts.
  const auto cursor = player_.position + cursorOffset(*input.look);
  const auto reach = collisionShape(room_->playerMask, cursor, 0, glm::vec2(2));
  f32 nearest = std::numeric_limits<f32>::infinity();
  for (usize index = 0; index < state_.enemies.size(); ++index) {
    const auto& enemy = state_.enemies[index];
    if (!lockTarget(enemy)) continue;
    const auto distance = glm::distance(enemy.position, cursor);
    const auto& mask = room_->enemyAssets.art(enemy.sprite()).mask;
    if (distance >= nearest || !overlaps(reach, collisionShape(mask, enemy.position, enemy.direction, {1, enemy.scaleY}))) continue;
    player_.lock = index;
    nearest = distance;
  }
  for (usize index = 0; state_.hall && index < hallTargets(); ++index) {
    const auto target = hallTarget(index);
    if (!target || glm::distance(*target, cursor) >= nearest || !overlaps(reach, collisionShape(room_->playerMask, *target))) continue;
    player_.lock = index;
    nearest = glm::distance(*target, cursor);
  }
  if (player_.lock) state_.sounds.push_back(Sound::Lock);
}

void WalkSession::stepCombat(const WalkInput& input) {
  constexpr i32 dropHoldSteps = 20;
  if (room_->rider) {
    stepRider(input);
    return;
  }
  // The revolver is only for the old man.
  if (player_.inventory.lastGun) return;
  if (player_.execution) {
    stepExecution(input.attackPressed);
    return;
  }
  if (player_.reload > 0) --player_.reload;
  if (input.attackPressed && openWindow()) return;
  if ((input.attackPressed || input.secondaryPressed || input.executePressed) && unlockCell()) return;
  if (input.attackPressed) takeKeys();
  if ((input.attackHeld || input.attackPressed) && tryDepositBriefcase()) return;
  // scrPlayerPickUp looks for a letter before anything else, with any weapon in the hands.
  if (input.secondaryReleased && player_.secondaryHold < dropHoldSteps && (takeLetter() || takeMask() || takeClub() || takeKeys())) {
    player_.secondaryHold = 0;
    return;
  }
  if (input.secondaryPressed) pickUpBriefcase();
  if (!player_.inventory.briefcase) {
    if (input.secondaryReleased) {
      if (player_.secondaryHold < dropHoldSteps && player_.reload == 0) changeWeapon(false);
      player_.secondaryHold = 0;
    } else if (input.secondaryHeld) {
      if (player_.secondaryHold < dropHoldSteps) ++player_.secondaryHold;
      if (player_.secondaryHold == dropHoldSteps && player_.reload == 0) {
        changeWeapon(true);
        ++player_.secondaryHold; // Suppress a second interaction until the button is released.
      }
    } else {
      player_.secondaryHold = 0;
    }
  }
  if (input.executePressed) {
    startExecution();
    if (player_.execution || player_.shield) return;
  }

  const auto slot = weaponSlot(player_.throwsKnife ? WeaponKind::ThrowingKnife : player_.inventory.weapon);
  const auto& timing = player_.inventory.briefcase ? bagTiming : attackTimings[slot];
  const auto& frames = player_.inventory.briefcase ? room_->bagAttack : room_->attacks[slot];
  if (player_.attacking) {
    player_.attackFrame += timing.frameSpeed;
    if (player_.attackFrame >= static_cast<f32>(frames.size())) {
      player_.attacking = false;
      if (!player_.throwsKnife) player_.scaleY = -player_.scaleY;
      player_.throwsKnife = false;
      if (player_.inventory.weapon == WeaponKind::BoilingPot) player_.inventory.weapon = WeaponKind::Pot;
    }
  }
  const auto* const gun = playerGun(player_.inventory.weapon);
  // A gun fires again only after its animation has ended.
  if ((input.attackHeld || input.attackPressed) && player_.reload == 0 && (!gun || (player_.inventory.ammo > 0 && !player_.attacking))) {
    player_.attacking = true;
    player_.throwsKnife = player_.inventory.weapon == WeaponKind::ThrowingKnife;
    player_.attackFrame = static_cast<f32>(timing.firstFrame);
    player_.reload = timing.reload;
    if (gun) {
      --player_.inventory.ammo;
      player_.muzzleLight = gun->light;
      if (isLoud(player_.inventory.weapon)) hearShot(*room_, player_.position, state_);
      fireGun(*room_, player_.inventory.weapon, player_.position, player_.facing, player_.scaleY, state_);
    } else if (player_.throwsKnife) {
      throwKnife(12, 2);
      player_.inventory = {};
      player_.scaleY = 1;
    } else {
      state_.sounds.push_back(Sound::Swing);
      if (player_.inventory.weapon == WeaponKind::BoilingPot) pourWater(*room_, player_.position, player_.facing, state_);
    }
  }
  // The source tests the two forward contact probes while the attack sprite is active.
  if (player_.attacking && !gun && !player_.throwsKnife) {
    // Every blow breaks a window. Only the water of the pot runs down the glass.
    if (player_.inventory.weapon != WeaponKind::BoilingPot) {
      const auto ahead = directionVector(player_.facing);
      const bool light = player_.inventory.weapon == WeaponKind::Drill || (player_.inventory.weapon == WeaponKind::None && !strongFists());
      if (breakGlass(*room_, state_, collisionShape(room_->playerMask, player_.position + 12.0F * ahead), ahead)) shakeCamera(state_.effects, light ? 2 : 4);
    }
    const auto weapon = playerMelee(*room_, player_.position, player_.facing, player_.inventory, state_, score_, strongFists());
    if (weapon != player_.inventory.weapon) {
      player_.inventory.weapon = weapon;
      player_.attacking = false;
    }
  }
}

i32 WalkSession::capacity(WeaponKind weapon) const {
  return player_.masked && player_.mask == ramiMask ? moreAmmo(magazine(weapon)) : magazine(weapon);
}

bool WalkSession::takeLetter() {
  const auto& token = room_->token;
  if (!token || state_.letterTaken || !overlaps(collisionShape(room_->playerMask, player_.position), token->bounds)) return false;
  state_.letterTaken = true;
  state_.sounds.push_back(Sound::Letter);
  hud_.showFind(letterMessage(token->letter));
  return true;
}

bool WalkSession::takeMask() {
  const auto reaches = [&](const HiddenMask& find, f32 distance) {
    return overlaps(collisionShape(room_->playerMask, player_.position + distance * directionVector(player_.facing)), find.bounds);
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
    return weapon.speed == 0 && glm::distance(player_.position, weapon.position) < 32;
  });
  if (pickup != state_.weapons.end()) {
    next = {pickup->kind, pickup->ammo};
    // Rami finds a third more in every gun. In the source the same gun gave more each time that it was thrown.
    if (capacity(next.weapon) > magazine(next.weapon) && !pickup->used) next.ammo = std::min(capacity(next.weapon), moreAmmo(next.ammo));
    score_.pickUp(pickup->kind, pickup->position, pickup->ammo > 0 ? exposureFactor(state_) : 0);
    state_.sounds.push_back(Sound::PickUp);
    state_.weapons.erase(pickup);
  }

  if (player_.inventory.weapon == WeaponKind::ThrowingKnife && !drop) {
    throwKnife(10, 5);
  } else if (player_.inventory.weapon != WeaponKind::None) {
    const f32 angle = player_.facing + (drop ? 90 : 0);
    auto position = player_.position;
    const auto delta = directionVector(angle);
    // Advance to the throw origin, stopping at the first solid mask or door.
    for (i32 pixel = 0; pixel < (drop ? 8 : 12); ++pixel) {
      const auto target = position + delta;
      if (!combatLineClear(*room_, state_, position, target)) break;
      position = target;
    }
    const auto direction = angle + std::uniform_real_distribution<f32>(drop ? -20 : -5, drop ? 20 : 5)(state_.random);
    const auto speed = drop ? std::uniform_real_distribution<f32>(1, 3)(state_.random) : 8.0F;
    state_.weapons.push_back(spawnWeaponDrop(player_.inventory.weapon, position, direction, speed, player_.inventory.ammo, state_.random));
    state_.weapons.back().used = true;
    // Dropping a weapon to the side is silent.
    if (!drop) state_.sounds.push_back(Sound::Throw);
  }
  player_.inventory = next;
  player_.attacking = false;
  player_.throwsKnife = false;
  // The knives have only pictures for one hand.
  if (next.weapon == WeaponKind::ThrowingKnife) player_.scaleY = 1;
}

// objThrowingWeapon starts in the right hand. It flies faster than other weapons and bounces less.
void WalkSession::throwKnife(f32 speed, f32 spread) {
  auto position = player_.position;
  const auto delta = directionVector(player_.facing - 35);
  for (i32 pixel = 0; pixel < 12; ++pixel) {
    const auto target = position + delta;
    if (!combatLineClear(*room_, state_, position, target)) break;
    position = target;
  }
  const auto direction = player_.facing + std::uniform_real_distribution<f32>(-spread, spread)(state_.random);
  state_.weapons.push_back(spawnWeaponDrop(player_.inventory.weapon, position, direction, speed, 0, state_.random));
  state_.weapons.back().used = true;
  state_.sounds.push_back(Sound::Throw);
}

void WalkSession::steamPots() {
  const auto steam = [&](glm::vec2 position) {
    if (chance(state_.effects, 5)) addSteam(state_.effects, position);
  };
  if (player_.inventory.weapon == WeaponKind::BoilingPot && !player_.execution && !player_.death) {
    steam(player_.position + 11.0F * directionVector(player_.facing - 33 * player_.scaleY));
  }
  for (const auto& weapon : state_.weapons) {
    if (weapon.kind == WeaponKind::BoilingPot && weapon.speed == 0) steam(weapon.position + 3.0F * directionVector(weapon.angle));
  }
}

void WalkSession::startExecution() {
  if (!room_->rider && cutThroatOfEnemy()) return;
  const auto playerShape = collisionShape(room_->playerMask, player_.position);
  for (usize index = 0; index < state_.enemies.size(); ++index) {
    auto& enemy = state_.enemies[index];
    if (!enemy.active || !enemy.knockedOut || enemy.executing) continue;
    const bool hobo = enemy.kind == EnemyKind::Hobo;
    if (hobo ? !(player_.inventory.unarmed() || player_.inventory.weapon == WeaponKind::Bat) : player_.reload > 0) continue;
    const auto shape = collisionShape(room_->enemyAssets.art(enemy.sprite()).mask,
                                      enemy.position, enemy.direction, glm::vec2(hobo ? 2 : 3));
    if (!overlaps(playerShape, shape) || !combatLineClear(*room_, state_, player_.position, enemy.position)) continue;
    // The police are no use as a shield. The source does nothing at all then, so the man would only get up again.
    if (oneHanded(player_.inventory.weapon) && player_.inventory.ammo > 0 && !hobo && !enemy.police) {
      takeShield(index);
      return;
    }
    // Nobody can be finished off with a gun. scrKillShield lets go of it and uses the fists.
    if (isGun(player_.inventory.weapon)) {
      letGoOfWeapon(1);
    }
    // The execution object takes the knocked-out instance's position and angle.
    auto previous = player_.position;
    player_.position = enemy.position;
    player_.facing = enemy.direction;
    player_.velocity = {0, 0};
    player_.attacking = false;
    player_.secondaryHold = 0;
    enemy.executing = true;
    if (room_->rider) {
      constexpr std::array blows{WeaponKind::Axe, WeaponKind::Bat, WeaponKind::Knife};
      player_.execution = Player::Execution{.target = index, .frame = 0, .previousPosition = previous,
                             .blow = blows[std::uniform_int_distribution<usize>(0, blows.size() - 1)(state_.random)]};
      return;
    }
    const bool punch = player_.inventory.unarmed();
    player_.execution = Player::Execution{index, punch ? 3.0F : 0.0F, 0, 0,
                           punch && !strongFists() ? std::uniform_int_distribution<i32>(1, 4)(state_.random) : 0, previous};
    if (player_.inventory.weapon == WeaponKind::Drill) state_.sounds.push_back(Sound::Drill);
    if (enemy.police) dropHat(state_.effects, false, player_.position + 22.0F * directionVector(player_.facing), player_.facing);
    return;
  }
  if (!room_->rider) snapNeckOfCrawler();
}

void WalkSession::stepExecution(bool attackPressed) {
  auto& execution = *player_.execution;
  // The biker uses his boot, his cleaver or a knife like these weapons.
  const auto held = room_->rider ? PlayerInventory{.weapon = execution.blow} : player_.inventory;
  const bool ambush = execution.style != Player::ExecutionStyle::Finish;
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
        addBloodPool(state_.effects, player_.position + glm::vec2(20, 24) * directionVector(player_.facing));
      } else {
        --execution.punches;
        execution.frame = 0;
      }
    }
  } else if (held.weapon == WeaponKind::Knife) {
    if (execution.frame < 4 && execution.frame + 0.15F >= 4) {
      cutThroat(state_.effects, player_.position, player_.facing);
      state_.sounds.insert(state_.sounds.end(), {Sound::Cut, Sound::Hit});
    }
    execution.frame += 0.15F;
    finished = execution.frame >= 7;
    if (finished) addBloodPool(state_.effects, player_.position + directionVector(player_.facing) * 24.0F);
  } else if (held.weapon == WeaponKind::Drill) {
    const auto head = player_.position + directionVector(player_.facing) * 24.0F;
    execution.frame += 0.2F;
    if (execution.frame > 3 && execution.frame < 17) drillBody(state_.effects, head, player_.facing, execution.frame < 4);
    finished = execution.frame >= 19;
    if (finished) addBloodPool(state_.effects, head);
  } else if (held.weapon == WeaponKind::BoilingPot) {
    const auto face = player_.position + directionVector(player_.facing) * 20.0F;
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
      pierceBody(state_.effects, player_.position + (whole ? 24.0F * directionVector(player_.facing) : 13.0F * directionVector(player_.facing - 5)), 3);
      shakeCamera(state_.effects, held.weapon == WeaponKind::Axe ? 8 : whole ? 5 : 2);
      state_.sounds.insert(state_.sounds.end(), {Sound::Cut, Sound::Hit});
      if (whole) state_.sounds.push_back(Sound::Punch);
    }
    execution.hurt = whole ? std::clamp(1 + (execution.frame - stab) * (0.2F / 0.15F), 0.0F, 3.0F) : std::min(execution.frame, 15.0F);
    if (whole && execution.frame < stab) execution.hurt = 0;
    finished = execution.frame >= (whole ? 8 : 19);
    if (finished) addBloodPool(state_.effects, player_.position + directionVector(player_.facing) * 24.0F);
  } else {
    // objPHoboBlunt needs one swing. objPBluntKill uses three.
    const i32 lastHurt = state_.enemies[execution.target].kind == EnemyKind::Hobo ? 4 : 11;
    if (execution.frame == 0 && execution.hurt == static_cast<f32>(execution.targetHurt) && attackPressed) {
      const bool once = strongFists() && lastHurt == 11;
      execution.targetHurt = once ? lastHurt : std::min(lastHurt, execution.targetHurt + 4);
      execution.hurt = once ? 8 : execution.hurt + 1;
      execution.frame = 7;
      bluntExecutionHit(state_.effects, player_.position, player_.facing, execution.targetHurt == lastHurt);
      state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::Punch});
    }
    execution.hurt = std::min(static_cast<f32>(execution.targetHurt), execution.hurt + 0.25F);
    execution.frame = std::max(0.0F, execution.frame - 0.5F);
    finished = execution.hurt == static_cast<f32>(lastHurt) && execution.frame == 0;
    if (finished) addBloodPool(state_.effects, player_.position + directionVector(player_.facing) * 11.0F);
  }
  if (!finished) return;

  if (!ambush) finishEnemy(state_.enemies[execution.target], held, state_, score_);
  // The cleaver and the boot have pictures of their own, and the last one shows the body.
  if (auto& victim = state_.enemies[execution.target]; room_->rider && execution.blow != WeaponKind::Knife) {
    victim.frame = static_cast<f32>(room_->enemyAssets.art(victim.sprite()).frames.size() - 1);
  }
  // GMX creates a new player after an execution.
  player_.wounds = 0;
  // objPHoboBash and objPHoboBlunt set alarm 2 of the new player.
  if (!ambush && state_.enemies[execution.target].kind == EnemyKind::Hobo) player_.sicknessDelay = player_.inventory.unarmed() ? 180 : 160;
  if (!ambush) {
    const bool blunt = !held.unarmed() && held.weapon != WeaponKind::Knife && held.weapon != WeaponKind::BoilingPot &&
                       held.weapon != WeaponKind::Cue && held.weapon != WeaponKind::BrokenCue && held.weapon != WeaponKind::Drill;
    player_.reload = blunt ? 10 : 30;
    if (player_.inventory.weapon == WeaponKind::BoilingPot) player_.inventory.weapon = WeaponKind::Pot;
    else if (player_.inventory.weapon == WeaponKind::Cue) player_.inventory.weapon = WeaponKind::BrokenCue;
    else if (player_.inventory.weapon == WeaponKind::BrokenCue) player_.inventory.weapon = WeaponKind::None;
  }
  // Restore a legal standing position if the execution was next to a wall.
  if (!placeFree(player_, ground(), player_.position)) {
    const auto away = -directionVector(player_.facing);
    for (i32 pixel = 1; pixel <= 16; ++pixel) {
      const auto target = player_.position + away * static_cast<f32>(pixel);
      if (placeFree(player_, ground(), target)) {
        player_.position = target;
        break;
      }
    }
    if (!placeFree(player_, ground(), player_.position)) player_.position = execution.previousPosition;
  }
  // A victim can lie behind a gap that is too narrow for the player. He goes back, or he could never leave that place again.
  const auto open = [&](glm::vec2 from, glm::vec2 to) {
    const auto steps = static_cast<i32>(std::ceil(glm::distance(from, to)));
    for (i32 step = 0; step < steps; ++step) {
      // glm::mix would round a coordinate that stays the same, and a body that touches a wall would be in it.
      if (!placeFree(player_, ground(), from + (to - from) * (static_cast<f32>(step) / static_cast<f32>(steps)))) return false;
    }
    return true;
  };
  const auto past = [&](glm::vec2 corner) { return open(player_.position, corner) && open(corner, execution.previousPosition); };
  const auto& before = execution.previousPosition;
  if (!open(player_.position, before) && !past({player_.position.x, before.y}) && !past({before.x, player_.position.y})) player_.position = before;
  player_.execution.reset();
}

}
