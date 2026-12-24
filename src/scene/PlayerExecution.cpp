#include "PlayerCombat.hpp"
#include "Angles.hpp"
#include "Gunfire.hpp"
#include "PlayerMovement.hpp"
#include "Results.hpp"
#include "SpriteDraws.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>

// Finishing somebody who lies on the floor.
namespace oh {
namespace {

// The frame of the execution in which the water comes out of the pot.
constexpr f32 pourFrame = 4;

// Each of these makes one step of its execution and returns true when the victim is dead.
bool bash(const Player& player, RoomState& state, Player::Execution& execution, bool strikes) {
  bool finished = false;
  // objEnemyBash waits at frame 3 for each new left mouse press. Here the button that began the execution strikes as well, or
  // the player would kneel on the man for as long as he presses the wrong one.
  if (execution.frame < 3) execution.frame = std::min(3.0F, execution.frame + 0.25F);
  else if (strikes) {
    shakeCamera(state.effects, execution.punches == 0 ? 5 : 3);
    state.sounds.push_back(Sound::WeaponHit);
    if (execution.punches == 0) {
      finished = true;
      state.sounds.insert(state.sounds.end(), {Sound::Hit, Sound::Punch});
      addBloodPool(state.effects, player.position + glm::vec2(20, 24) * directionVector(player.facing));
    } else {
      --execution.punches;
      execution.frame = 0;
    }
  }
  return finished;
}

bool slit(const Player& player, RoomState& state, Player::Execution& execution) {
  if (execution.frame < 4 && execution.frame + 0.15F >= 4) {
    cutThroat(state.effects, player.position, player.facing);
    state.sounds.insert(state.sounds.end(), {Sound::Cut, Sound::Hit});
  }
  execution.frame += 0.15F;
  const bool finished = execution.frame >= 7;
  if (finished) addBloodPool(state.effects, player.position + directionVector(player.facing) * 24.0F);
  return finished;
}

bool drill(const Player& player, RoomState& state, Player::Execution& execution) {
  const auto head = player.position + directionVector(player.facing) * 24.0F;
  execution.frame += 0.2F;
  if (execution.frame > 3 && execution.frame < 17) drillBody(state.effects, head, player.facing, execution.frame < 4);
  const bool finished = execution.frame >= 19;
  if (finished) addBloodPool(state.effects, head);
  return finished;
}

bool scald(const Player& player, RoomState& state, Player::Execution& execution) {
  const auto face = player.position + directionVector(player.facing) * 20.0F;
  if (execution.frame < pourFrame && execution.frame + 0.15F >= pourFrame) {
    state.sounds.push_back(Sound::Scald);
    addWaterPool(state.effects, face);
    for (i32 index = 0; index < 4; ++index) addSteam(state.effects, face);
  }
  execution.frame += 0.15F;
  if (execution.frame >= pourFrame) {
    if (chance(state.effects, 3)) addSteam(state.effects, face);
    execution.hurt = execution.hurt < 13 ? execution.hurt + 0.2F : 6;
  }
  return execution.frame >= 13;
}

bool pierce(const Player& player, RoomState& state, Player::Execution& execution, WeaponKind weapon) {
  const bool whole = weapon != WeaponKind::BrokenCue;
  const auto stab = whole ? 5.0F : 16.0F;
  const auto before = execution.frame;
  execution.frame += 0.15F;
  if (before < stab && execution.frame >= stab) {
    pierceBody(state.effects, player.position + (whole ? 24.0F * directionVector(player.facing) : 13.0F * directionVector(player.facing - 5)), 3);
    shakeCamera(state.effects, weapon == WeaponKind::Axe ? 8 : whole ? 5 : 2);
    state.sounds.insert(state.sounds.end(), {Sound::Cut, Sound::Hit});
    if (whole) state.sounds.push_back(Sound::Punch);
  }
  execution.hurt = whole ? std::clamp(1 + (execution.frame - stab) * (0.2F / 0.15F), 0.0F, 3.0F) : std::min(execution.frame, 15.0F);
  if (whole && execution.frame < stab) execution.hurt = 0;
  const bool finished = execution.frame >= (whole ? 8 : 19);
  if (finished) addBloodPool(state.effects, player.position + directionVector(player.facing) * 24.0F);
  return finished;
}

bool club(const Player& player, RoomState& state, Player::Execution& execution, bool strikes) {
  // objPHoboBlunt needs one swing. objPBluntKill uses three.
  const i32 lastHurt = state.enemies[execution.target].kind == EnemyKind::Hobo ? 4 : 11;
  if (execution.frame == 0 && execution.hurt == static_cast<f32>(execution.targetHurt) && strikes) {
    const bool once = player.strongFists() && lastHurt == 11;
    execution.targetHurt = once ? lastHurt : std::min(lastHurt, execution.targetHurt + 4);
    execution.hurt = once ? 8 : execution.hurt + 1;
    execution.frame = 7;
    bluntExecutionHit(state.effects, player.position, player.facing, execution.targetHurt == lastHurt);
    state.sounds.insert(state.sounds.end(), {Sound::Hit, Sound::Punch});
  }
  execution.hurt = std::min(static_cast<f32>(execution.targetHurt), execution.hurt + 0.25F);
  execution.frame = std::max(0.0F, execution.frame - 0.5F);
  const bool finished = execution.hurt == static_cast<f32>(lastHurt) && execution.frame == 0;
  if (finished) addBloodPool(state.effects, player.position + directionVector(player.facing) * 11.0F);
  return finished;
}

bool finish(const Player& player, RoomState& state, Player::Execution& execution, const PlayerInventory& held, bool strikes) {
  if (held.unarmed()) return bash(player, state, execution, strikes);
  switch (held.weapon) {
    case WeaponKind::Knife: return slit(player, state, execution);
    case WeaponKind::Drill: return drill(player, state, execution);
    case WeaponKind::BoilingPot: return scald(player, state, execution);
    case WeaponKind::Cue:
    case WeaponKind::BrokenCue:
    case WeaponKind::Axe: return pierce(player, state, execution, held.weapon);
    default: return club(player, state, execution, strikes);
  }
}

// Puts the player where he can stand and walk again. A victim can lie at a wall or behind a gap.
void standUp(Player& player, const Ground& ground, glm::vec2 before) {
  // Restore a legal standing position if the execution was next to a wall.
  if (!placeFree(player, ground, player.position)) {
    const auto away = -directionVector(player.facing);
    for (i32 pixel = 1; pixel <= 16; ++pixel) {
      const auto target = player.position + away * static_cast<f32>(pixel);
      if (placeFree(player, ground, target)) {
        player.position = target;
        break;
      }
    }
    if (!placeFree(player, ground, player.position)) player.position = before;
  }
  // A victim can lie behind a gap that is too narrow for the player. He goes back, or he could never leave that place again.
  const auto open = [&](glm::vec2 from, glm::vec2 to) {
    const auto steps = static_cast<i32>(std::ceil(glm::distance(from, to)));
    for (i32 step = 0; step < steps; ++step) {
      // glm::mix would round a coordinate that stays the same, and a body that touches a wall would be in it.
      if (!placeFree(player, ground, from + (to - from) * (static_cast<f32>(step) / static_cast<f32>(steps)))) return false;
    }
    return true;
  };
  const auto past = [&](glm::vec2 corner) { return open(player.position, corner) && open(corner, before); };
  if (!open(player.position, before) && !past({player.position.x, before.y}) && !past({before.x, player.position.y})) player.position = before;
}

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

void stepExecution(Player& player, const PlayerWorld& world, bool strikes) {
  auto& execution = *player.execution;
  // The biker uses his boot, his cleaver or a knife like these weapons.
  const auto held = world.room.rider ? PlayerInventory{.weapon = execution.blow} : player.inventory;
  const bool ambush = execution.style != Player::ExecutionStyle::Finish;
  if (!(ambush ? stepAmbush(player, world) : finish(player, world.state, execution, held, strikes))) return;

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
  standUp(player, world.ground(), execution.previousPosition);
  player.execution.reset();
}

const std::vector<SpriteDraw>& executionFrames(const Player& player, const Room& room, const RoomState& state) {
  const auto& execution = *player.execution;
  if (execution.style != Player::ExecutionStyle::Finish) return execution.style == Player::ExecutionStyle::Throat ? room.throat : room.snap;
  if (room.rider) return execution.blow == WeaponKind::Knife ? room.rider->slit : execution.blow == WeaponKind::Axe ? room.rider->stomp : room.rider->chop;
  const auto& victim = state.enemies[execution.target];
  const bool fists = player.inventory.unarmed();
  if (victim.police && fists) return room.policeBash;
  if (victim.police && player.inventory.weapon == WeaponKind::Drill) return room.policeDrill;
  if (victim.kind == EnemyKind::Hobo && fists) return room.enemyAssets.hoboBash;
  return player.inventory.briefcase ? room.bagExecution : room.executions[weaponSlot(player.throwsKnife ? WeaponKind::ThrowingKnife : player.inventory.weapon)];
}

CollisionShape touchingShape(const Player& player, const Room& room, const RoomState& state) {
  if (!player.execution) return collisionShape(room.playerMask, player.position);
  // The execution objects of the source have no mask of their own, so their sprites collide: he with his weapon, and with
  // fists, a knife or a drill also the victim. GameMaker tests the pixels, and this is the box around them.
  const auto& frame = frameAt(executionFrames(player, room, state), player.execution->frame);
  return collisionShape(room.executionMasks.at(frame.texture), player.position, player.facing);
}

}
