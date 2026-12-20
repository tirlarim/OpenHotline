#include "PlayerCombat.hpp"

#include "Angles.hpp"
#include "Gunfire.hpp"
#include "PlayerMovement.hpp"
#include "Results.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

// Finishing somebody who lies on the floor.
namespace oh {
namespace {

// The frame of the execution in which the water comes out of the pot.
constexpr f32 pourFrame = 4;

}

void startExecution(Player& player, const PlayerWorld& world) {
  if (!world.room.rider && cutThroatOfEnemy(player, world)) return;
  const auto playerShape = collisionShape(world.room.playerMask, player.position);
  for (usize index = 0; index < world.state.enemies.size(); ++index) {
    auto& enemy = world.state.enemies[index];
    if (!enemy.active || !enemy.knockedOut || enemy.executing) continue;
    const bool hobo = enemy.kind == EnemyKind::Hobo;
    if (hobo ? !(player.inventory.unarmed() || player.inventory.weapon == WeaponKind::Bat) : player.reload > 0) continue;
    const auto shape = collisionShape(world.room.enemyAssets.art(enemy.sprite()).mask,
                                      enemy.position, enemy.direction, glm::vec2(hobo ? 2 : 3));
    if (!overlaps(playerShape, shape) || !combatLineClear(world.room, world.state, player.position, enemy.position)) continue;
    // The police are no use as a shield. The source does nothing at all then, so the man would only get up again.
    if (oneHanded(player.inventory.weapon) && player.inventory.ammo > 0 && !hobo && !enemy.police) {
      takeShield(player, world, index);
      return;
    }
    // Nobody can be finished off with a gun. scrKillShield lets go of it and uses the fists.
    if (isGun(player.inventory.weapon)) {
      letGoOfWeapon(player, world.state, 1);
    }
    // The execution object takes the knocked-out instance's position and angle.
    auto previous = player.position;
    player.position = enemy.position;
    player.facing = enemy.direction;
    player.velocity = {0, 0};
    player.attacking = false;
    player.secondaryHold = 0;
    enemy.executing = true;
    if (world.room.rider) {
      constexpr std::array blows{WeaponKind::Axe, WeaponKind::Bat, WeaponKind::Knife};
      player.execution = Player::Execution{.target = index, .frame = 0, .previousPosition = previous,
                             .blow = blows[std::uniform_int_distribution<usize>(0, blows.size() - 1)(world.state.random)]};
      return;
    }
    const bool punch = player.inventory.unarmed();
    player.execution = Player::Execution{index, punch ? 3.0F : 0.0F, 0, 0,
                           punch && !player.strongFists() ? std::uniform_int_distribution<i32>(1, 4)(world.state.random) : 0, previous};
    if (player.inventory.weapon == WeaponKind::Drill) world.state.sounds.push_back(Sound::Drill);
    if (enemy.police) dropHat(world.state.effects, false, player.position + 22.0F * directionVector(player.facing), player.facing);
    return;
  }
  if (!world.room.rider) snapNeckOfCrawler(player, world);
}

void stepExecution(Player& player, const PlayerWorld& world, bool attackPressed) {
  auto& execution = *player.execution;
  // The biker uses his boot, his cleaver or a knife like these weapons.
  const auto held = world.room.rider ? PlayerInventory{.weapon = execution.blow} : player.inventory;
  const bool ambush = execution.style != Player::ExecutionStyle::Finish;
  bool finished = false;
  if (ambush) {
    finished = stepAmbush(player, world);
  } else if (held.unarmed()) {
    // objEnemyBash waits at frame 3 for each new left mouse press.
    if (execution.frame < 3) execution.frame = std::min(3.0F, execution.frame + 0.25F);
    else if (attackPressed) {
      shakeCamera(world.state.effects, execution.punches == 0 ? 5 : 3);
      world.state.sounds.push_back(Sound::WeaponHit);
      if (execution.punches == 0) {
        finished = true;
        world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::Punch});
        addBloodPool(world.state.effects, player.position + glm::vec2(20, 24) * directionVector(player.facing));
      } else {
        --execution.punches;
        execution.frame = 0;
      }
    }
  } else if (held.weapon == WeaponKind::Knife) {
    if (execution.frame < 4 && execution.frame + 0.15F >= 4) {
      cutThroat(world.state.effects, player.position, player.facing);
      world.state.sounds.insert(world.state.sounds.end(), {Sound::Cut, Sound::Hit});
    }
    execution.frame += 0.15F;
    finished = execution.frame >= 7;
    if (finished) addBloodPool(world.state.effects, player.position + directionVector(player.facing) * 24.0F);
  } else if (held.weapon == WeaponKind::Drill) {
    const auto head = player.position + directionVector(player.facing) * 24.0F;
    execution.frame += 0.2F;
    if (execution.frame > 3 && execution.frame < 17) drillBody(world.state.effects, head, player.facing, execution.frame < 4);
    finished = execution.frame >= 19;
    if (finished) addBloodPool(world.state.effects, head);
  } else if (held.weapon == WeaponKind::BoilingPot) {
    const auto face = player.position + directionVector(player.facing) * 20.0F;
    if (execution.frame < pourFrame && execution.frame + 0.15F >= pourFrame) {
      world.state.sounds.push_back(Sound::Scald);
      addWaterPool(world.state.effects, face);
      for (i32 index = 0; index < 4; ++index) addSteam(world.state.effects, face);
    }
    execution.frame += 0.15F;
    if (execution.frame >= pourFrame) {
      if (chance(world.state.effects, 3)) addSteam(world.state.effects, face);
      execution.hurt = execution.hurt < 13 ? execution.hurt + 0.2F : 6;
    }
    finished = execution.frame >= 13;
  } else if (held.weapon == WeaponKind::Cue || held.weapon == WeaponKind::BrokenCue || held.weapon == WeaponKind::Axe) {
    const bool whole = held.weapon != WeaponKind::BrokenCue;
    const auto stab = whole ? 5.0F : 16.0F;
    const auto before = execution.frame;
    execution.frame += 0.15F;
    if (before < stab && execution.frame >= stab) {
      pierceBody(world.state.effects, player.position + (whole ? 24.0F * directionVector(player.facing) : 13.0F * directionVector(player.facing - 5)), 3);
      shakeCamera(world.state.effects, held.weapon == WeaponKind::Axe ? 8 : whole ? 5 : 2);
      world.state.sounds.insert(world.state.sounds.end(), {Sound::Cut, Sound::Hit});
      if (whole) world.state.sounds.push_back(Sound::Punch);
    }
    execution.hurt = whole ? std::clamp(1 + (execution.frame - stab) * (0.2F / 0.15F), 0.0F, 3.0F) : std::min(execution.frame, 15.0F);
    if (whole && execution.frame < stab) execution.hurt = 0;
    finished = execution.frame >= (whole ? 8 : 19);
    if (finished) addBloodPool(world.state.effects, player.position + directionVector(player.facing) * 24.0F);
  } else {
    // objPHoboBlunt needs one swing. objPBluntKill uses three.
    const i32 lastHurt = world.state.enemies[execution.target].kind == EnemyKind::Hobo ? 4 : 11;
    if (execution.frame == 0 && execution.hurt == static_cast<f32>(execution.targetHurt) && attackPressed) {
      const bool once = player.strongFists() && lastHurt == 11;
      execution.targetHurt = once ? lastHurt : std::min(lastHurt, execution.targetHurt + 4);
      execution.hurt = once ? 8 : execution.hurt + 1;
      execution.frame = 7;
      bluntExecutionHit(world.state.effects, player.position, player.facing, execution.targetHurt == lastHurt);
      world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::Punch});
    }
    execution.hurt = std::min(static_cast<f32>(execution.targetHurt), execution.hurt + 0.25F);
    execution.frame = std::max(0.0F, execution.frame - 0.5F);
    finished = execution.hurt == static_cast<f32>(lastHurt) && execution.frame == 0;
    if (finished) addBloodPool(world.state.effects, player.position + directionVector(player.facing) * 11.0F);
  }
  if (!finished) return;

  if (!ambush) finishEnemy(world.state.enemies[execution.target], held, world.state, world.score);
  // The cleaver and the boot have pictures of their own, and the last one shows the body.
  if (auto& victim = world.state.enemies[execution.target]; world.room.rider && execution.blow != WeaponKind::Knife) {
    victim.frame = static_cast<f32>(world.room.enemyAssets.art(victim.sprite()).frames.size() - 1);
  }
  // GMX creates a new player after an execution.
  player.wounds = 0;
  // objPHoboBash and objPHoboBlunt set alarm 2 of the new player.
  if (!ambush && world.state.enemies[execution.target].kind == EnemyKind::Hobo) player.sicknessDelay = player.inventory.unarmed() ? 180 : 160;
  if (!ambush) {
    const bool blunt = !held.unarmed() && held.weapon != WeaponKind::Knife && held.weapon != WeaponKind::BoilingPot &&
                       held.weapon != WeaponKind::Cue && held.weapon != WeaponKind::BrokenCue && held.weapon != WeaponKind::Drill;
    player.reload = blunt ? 10 : 30;
    if (player.inventory.weapon == WeaponKind::BoilingPot) player.inventory.weapon = WeaponKind::Pot;
    else if (player.inventory.weapon == WeaponKind::Cue) player.inventory.weapon = WeaponKind::BrokenCue;
    else if (player.inventory.weapon == WeaponKind::BrokenCue) player.inventory.weapon = WeaponKind::None;
  }
  // Restore a legal standing position if the execution was next to a wall.
  if (!placeFree(player, world.ground(), player.position)) {
    const auto away = -directionVector(player.facing);
    for (i32 pixel = 1; pixel <= 16; ++pixel) {
      const auto target = player.position + away * static_cast<f32>(pixel);
      if (placeFree(player, world.ground(), target)) {
        player.position = target;
        break;
      }
    }
    if (!placeFree(player, world.ground(), player.position)) player.position = execution.previousPosition;
  }
  // A victim can lie behind a gap that is too narrow for the player. He goes back, or he could never leave that place again.
  const auto open = [&](glm::vec2 from, glm::vec2 to) {
    const auto steps = static_cast<i32>(std::ceil(glm::distance(from, to)));
    for (i32 step = 0; step < steps; ++step) {
      // glm::mix would round a coordinate that stays the same, and a body that touches a wall would be in it.
      if (!placeFree(player, world.ground(), from + (to - from) * (static_cast<f32>(step) / static_cast<f32>(steps)))) return false;
    }
    return true;
  };
  const auto past = [&](glm::vec2 corner) { return open(player.position, corner) && open(corner, execution.previousPosition); };
  const auto& before = execution.previousPosition;
  if (!open(player.position, before) && !past({player.position.x, before.y}) && !past({before.x, player.position.y})) player.position = before;
  player.execution.reset();
}

}
