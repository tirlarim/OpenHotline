#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

void shoot(const EnemyEnvironment& world, EnemyState& enemy, f32 aim, WalkRoomState& state) {
  if (enemy.attackReload > 0) --enemy.attackReload;
  else if (enemy.ammo > 0) fireEnemyGun(world.room, enemy, aim, state);
}

// objPolicePatrol goes around the furniture and the windows. Everybody else shoots over them.
bool walksAround(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player) {
  return enemy.police && enemy.kind == EnemyKind::Guard && startPath(world, enemy, player, EnemyMode::Navigate);
}

// scrChargeSearch runs in every step of an attack.
void keepSight(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player) {
  switch (look(world, enemy, player)) {
    case Sight::Clear:
      if (enemy.mode != EnemyMode::Charge) startCharge(enemy);
      break;
    case Sight::ThroughFurniture:
      if (!walksAround(world, enemy, player)) enemy.mode = EnemyMode::Aim;
      break;
    case Sight::Blocked:
      enemy.speed = 0;
      if (!startPath(world, enemy, player, EnemyMode::Navigate)) resumePost(world, enemy);
      break;
  }
}

// Comes closer and fires all the time.
void charge(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player, WalkRoomState& state) {
  const auto delta = player - enemy.position;
  const auto distance = glm::length(delta);
  auto aim = enemy.direction;
  if (distance > 80) {
    const auto velocity = enemy.speed * directionVector(enemy.direction) + delta / distance * 0.25F;
    enemy.speed = std::min(3.0F, glm::length(velocity));
    if (enemy.speed > 0) enemy.direction = directionOf(velocity);
    aim = directionOf(delta);
  } else {
    enemy.speed = std::max(0.0F, enemy.speed - 0.25F);
    if (distance > 0) enemy.direction = turnToward(enemy.direction, directionOf(delta), 10);
    aim = enemy.direction;
  }
  shoot(world, enemy, aim, state);
  if (enemy.speed > 0 && !moveEnemy(world, enemy, enemy.speed * directionVector(enemy.direction))) enemy.speed = 0;
  keepSight(world, enemy, player);
}

// Stands behind furniture and fires over it.
void aimOver(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player, WalkRoomState& state) {
  enemy.speed = 0;
  if (enemy.ammo == 0) return;
  const auto delta = player - enemy.position;
  const auto distance = glm::length(delta);
  if (distance > 280) {
    if (!startPath(world, enemy, player, EnemyMode::Navigate)) resumePost(world, enemy);
    return;
  }
  if (distance > 0) enemy.direction = distance > 80 ? directionOf(delta) : turnToward(enemy.direction, directionOf(delta), 10);
  shoot(world, enemy, enemy.direction, state);
  keepSight(world, enemy, player);
}

void notice(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player) {
  if (enemy.checkDelay > 0) {
    --enemy.checkDelay;
  } else {
    enemy.checkDelay = 30;
    if (glm::distance(enemy.position, player) < 220 || enemy.speed > 0) {
      const auto sight = look(world, enemy, player);
      if (sight == Sight::Clear && enemy.alertDelay < 0) enemy.alertDelay = 15;
      if (sight == Sight::ThroughFurniture) {
        stopPath(enemy);
        enemy.alertDelay = -1;
        if (!walksAround(world, enemy, player)) enemy.mode = EnemyMode::Aim;
        return;
      }
    }
  }
  if (enemy.alertDelay > 0 && --enemy.alertDelay == 0) startCharge(enemy);
}

// Stands or walks in a random direction and turns back at walls.
void wander(const EnemyEnvironment& world, EnemyState& enemy, std::mt19937& random) {
  if (enemy.turnDelay > 0) {
    --enemy.turnDelay;
  } else {
    enemy.turnDelay = randomInt(random, 60, 119);
    enemy.direction = randomBetween(random, 0, 360);
    enemy.speed = static_cast<f32>(randomInt(random, 0, 1));
    if (enemy.speed == 0) enemy.frame = 0;
  }
  if (enemy.speed == 0) return;
  auto velocity = directionVector(enemy.direction);
  const auto blocked = [&](glm::vec2 move) { return !freePosition(world, enemyShape(world.room, enemy, enemy.position + move * 3.0F)); };
  if (blocked(velocity)) {
    const bool sideways = blocked({velocity.x, 0});
    const bool upright = blocked({0, velocity.y});
    if (sideways) velocity.x = -velocity.x;
    if (upright) velocity.y = -velocity.y;
    enemy.direction = directionOf(velocity);
  }
  moveEnemy(world, enemy, velocity);
}

}

void stepAmbusher(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, WalkRoomState& state) {
  constexpr f32 rising = 0.25F;
  constexpr i32 firstShot = 20;
  constexpr i32 nextShot = 2;
  // He kneels in the last frame and aims in the first one.
  const auto kneeling = static_cast<f32>(world.room.enemyAssets.art(EnemySprite::Kneel).frames.size() - 1);
  if (!player || look(world, enemy, *player) == Sight::Blocked) {
    enemy.attackReload = firstShot;
    enemy.frame = std::min(kneeling, enemy.frame + rising);
    enemy.direction = enemy.startDirection;
    enemy.recoil = 0;
    return;
  }
  if (enemy.frame > 0) {
    enemy.direction = enemy.startDirection;
    enemy.frame -= rising;
  } else {
    enemy.direction = turnToward(enemy.direction, directionOf(*player - enemy.position), 10);
  }
  if (enemy.frame > 0) return;
  if (enemy.attackReload > 0) {
    --enemy.attackReload;
    return;
  }
  enemy.attackReload = nextShot;
  enemy.recoil = 1;
  fireAmbusherGun(enemy, state);
}

void stepGunman(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, WalkRoomState& state) {
  enemy.light = std::max(0.0F, enemy.light - 1);
  enemy.recoil = std::max(0.0F, enemy.recoil - 0.5F);
  if (!player && enemy.mode != EnemyMode::Patrol) resumePost(world, enemy);

  if (enemy.mode == EnemyMode::Search) {
    if (player) notice(world, enemy, *player);
    if (enemy.mode != EnemyMode::Search) return;
    enemy.frame += 0.2F;
    if (enemy.frame >= static_cast<f32>(world.room.enemyAssets.art(enemy.sprite()).frames.size())) resumePost(world, enemy);
    return;
  }
  if (player && (enemy.mode == EnemyMode::Patrol || enemy.mode == EnemyMode::Return)) notice(world, enemy, *player);
  if (enemy.mode == EnemyMode::Navigate || enemy.mode == EnemyMode::Return) leaveWall(world, enemy);
  if (enemy.mode == EnemyMode::Patrol && enemy.kind == EnemyKind::Gunman && enemy.speed > 0) leaveWall(world, enemy);
  if (enemy.mode == EnemyMode::Patrol && enemy.police && enemy.kind != EnemyKind::Gunman) {
    // Two of the police stand with their masks in a wall and in a cabinet. In the source one of them never sees the player.
    const auto before = enemy.position;
    leaveWall(world, enemy);
    if (enemy.kind == EnemyKind::Sentry && enemy.position != before) enemy.spawn = enemy.position;
  }
  switch (enemy.mode) {
    case EnemyMode::Charge: charge(world, enemy, *player, state); break;
    case EnemyMode::Aim: aimOver(world, enemy, *player, state); break;
    case EnemyMode::Navigate:
      if (enemy.checkDelay > 0) --enemy.checkDelay;
      navigate(world, enemy, *player);
      break;
    case EnemyMode::Patrol:
      if (enemy.kind == EnemyKind::Sentry) enemy.speed = 0;
      else if (enemy.kind == EnemyKind::Guard) patrol(world, enemy);
      // An officer finds his way in Raid.cpp.
      else if (enemy.kind == EnemyKind::Officer) break;
      // The tutorial keeps everybody in his place.
      else if (world.room.id != RoomId::Tutorial) wander(world, enemy, state.random);
      break;
    case EnemyMode::Return:
      if (followPath(world, enemy) == PathProgress::Moving) break;
      stopPath(enemy);
      enemy.mode = EnemyMode::Patrol;
      enemy.speed = 0;
      break;
    default: break;
  }
  if (enemy.speed > 0) animate(world.room, enemy, enemy.speed * 0.1F);
}

}
