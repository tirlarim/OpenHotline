#include "Enemy.hpp"
#include "WalkRoom.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {
namespace {

float randomBetween(std::mt19937& random, float minimum, float maximum) {
  return std::uniform_real_distribution<float>(minimum, maximum)(random);
}

int randomInt(std::mt19937& random, int minimum, int maximum) {
  return std::uniform_int_distribution<int>(minimum, maximum)(random);
}

glm::vec2 directionVector(float direction) {
  const auto angle = glm::radians(direction);
  return {std::cos(angle), -std::sin(angle)};
}

float facing(glm::vec2 delta) {
  return glm::degrees(std::atan2(-delta.y, delta.x));
}

float turnToward(float direction, float target, float amount) {
  const auto delta = std::remainder(target - direction, 360.0F);
  return direction + std::clamp(delta, -amount, amount);
}

CollisionShape enemyShape(const WalkRoom& room, const EnemyState& enemy, glm::vec2 position) {
  return collisionShape(room.enemyAssets.art(enemy.sprite()).mask, position, enemy.direction, {1, enemy.scaleY});
}

bool freePosition(const WalkRoom& room, const CollisionShape& shape) {
  const auto bounds = enclosingBox(shape);
  if (bounds.left < 0 || bounds.top < 0 ||
      bounds.right > static_cast<float>(room.scenery.camera.width) ||
      bounds.bottom > static_cast<float>(room.scenery.camera.height)) return false;
  for (const auto& obstacle : room.obstacles) {
    if (bounds.left >= obstacle.right || bounds.right <= obstacle.left ||
        bounds.top >= obstacle.bottom || bounds.bottom <= obstacle.top) continue;
    if (overlaps(shape, obstacle)) return false;
  }
  return true;
}

bool clearSight(const WalkRoom& room, const EnemyState& enemy, glm::vec2 target,
                const std::vector<DoorState>& doors, float precision) {
  const auto delta = target - enemy.position;
  const auto distance = glm::length(delta);
  if (distance <= precision) return true;
  const auto step = delta / distance * precision;
  const auto samples = static_cast<int>(std::round(distance / precision));
  for (int index = 1; index <= samples; ++index) {
    const auto shape = enemyShape(room, enemy, enemy.position + step * static_cast<float>(index));
    if (!freePosition(room, shape)) return false;
    for (std::size_t door = 0; door < doors.size(); ++door) {
      if (overlaps(shape, doors[door].shape(room.doors[door]))) return false;
    }
  }
  return true;
}

enum class Sight { Clear, Blocked, ThroughFurniture };

Sight look(const WalkRoom& room, const EnemyState& enemy, glm::vec2 target, const std::vector<DoorState>& doors) {
  const auto delta = target - enemy.position;
  const auto distance = glm::length(delta);
  if (distance <= 8) return Sight::Clear;
  const auto step = delta / distance * 4.0F;
  const auto samples = static_cast<int>(std::round((distance - 8) / 4));
  auto result = Sight::Clear;
  for (int index = 0; index < samples; ++index) {
    const auto shape = enemyShape(room, enemy, enemy.position + step * static_cast<float>(index));
    const auto bounds = enclosingBox(shape);
    for (const auto& obstacle : room.obstacles) {
      if (bounds.left >= obstacle.right || bounds.right <= obstacle.left ||
          bounds.top >= obstacle.bottom || bounds.bottom <= obstacle.top || !overlaps(shape, obstacle)) continue;
      // scrLook turns objFurniture non-solid and reports it as a see-through obstruction.
      const auto furniture = std::ranges::any_of(room.furniture, [&](const auto& box) {
        return box.left == obstacle.left && box.top == obstacle.top &&
               box.right == obstacle.right && box.bottom == obstacle.bottom;
      });
      if (!furniture) return Sight::Blocked;
      result = Sight::ThroughFurniture;
    }
    for (std::size_t door = 0; door < doors.size(); ++door) {
      if (overlaps(shape, doors[door].shape(room.doors[door]))) return Sight::Blocked;
    }
  }
  return result;
}

bool moveEnemy(const WalkRoom& room, EnemyState& enemy, glm::vec2 delta) {
  const auto before = enemy.position;
  const auto target = before + delta;
  if (freePosition(room, enemyShape(room, enemy, target))) {
    enemy.position = target;
    return enemy.position != before;
  }
  const auto tryMove = [&](glm::vec2 move) {
    const auto position = enemy.position + move;
    if (freePosition(room, enemyShape(room, enemy, position))) enemy.position = position;
  };
  tryMove({delta.x, 0});
  tryMove({0, delta.y});
  return enemy.position != before;
}

void animate(const WalkRoom& room, EnemyState& enemy, float increment) {
  const auto frames = static_cast<float>(room.enemyAssets.art(enemy.sprite()).frames.size());
  enemy.frame = std::fmod(enemy.frame + increment, frames);
}

bool isIdle(const EnemyState& enemy) {
  return enemy.kind == EnemyKind::Pee || enemy.kind == EnemyKind::Smoke;
}

void knockOut(EnemyState& enemy, const DoorDefinition& door, const DoorState& state,
              std::vector<WeaponDrop>& weapons, std::mt19937& random) {
  // In the Metro, a slammed idle enemy drops a bat (horizontal door) or knife (vertical door).
  auto weapon = enemy.weapon;
  if (isIdle(enemy)) {
    weapon = door.horizontal ? WeaponKind::Bat : WeaponKind::Knife;
    enemy.ammo = door.horizontal ? 0 : 24;
  }
  const float base = door.horizontal ? (state.swingSpeed > 0 ? 90.0F : 270.0F)
                                    : (state.swingSpeed > 0 ? 0.0F : 180.0F);
  if (weapon != WeaponKind::None) {
    weapons.push_back({weapon, enemy.position, base + randomBetween(random, -15, 15) + 25,
                       randomBetween(random, 1, 3), randomBetween(random, 0, 360),
                       randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F,
                       randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F, enemy.ammo});
  }
  enemy.weapon = WeaponKind::None;
  enemy.ammo = 0;
  enemy.knockedOut = true;
  enemy.mode = EnemyMode::Idle;
  enemy.alertDelay = -1;
  enemy.attacking = false;
  enemy.path.clear();
  enemy.waypoint = 0;
  enemy.direction = base + randomBetween(random, -15, 15);
  enemy.speed = std::abs(state.swingSpeed) * 0.5F;
  enemy.frame = 1;
  enemy.recovery = randomBetween(random, 100, 220);
}

void stepKnockedOut(const WalkRoom& room, EnemyState& enemy) {
  if (enemy.speed > 0) {
    if (moveEnemy(room, enemy, enemy.speed * directionVector(enemy.direction))) {
      enemy.speed = std::max(0.0F, enemy.speed - 0.1F);
    } else {
      enemy.speed = 0;
    }
    return;
  }
  if (enemy.recovery > 0) {
    enemy.recovery -= 1;
    return;
  }
  enemy.frame += 0.35F;
  if (enemy.frame < static_cast<float>(room.enemyAssets.art(EnemySprite::KnockedOut).frames.size())) return;
  enemy.knockedOut = false;
  enemy.kind = EnemyKind::Unarmed;
  enemy.mode = EnemyMode::Idle;
  enemy.direction -= 180;
  enemy.frame = 0;
  enemy.checkDelay = 0;
  if (!freePosition(room, enemyShape(room, enemy, enemy.position))) enemy.position = enemy.spawn;
}

void stepIdle(const WalkRoom& room, EnemyState& enemy, std::optional<glm::vec2> player,
              const std::vector<DoorState>& doors, std::mt19937& random) {
  if (enemy.kind == EnemyKind::Pee) {
    animate(room, enemy, 0.15F);
  } else if (enemy.smokeDelay > 0) {
    --enemy.smokeDelay;
  } else {
    enemy.frame += 0.2F;
    if (enemy.frame >= static_cast<float>(room.enemyAssets.art(EnemySprite::Smoke).frames.size())) {
      enemy.frame = 0;
      enemy.smokeDelay = randomInt(random, 100, 299);
    }
  }
  if (enemy.checkDelay > 0) {
    --enemy.checkDelay;
    return;
  }
  enemy.checkDelay = enemy.kind == EnemyKind::Pee ? 20 : 15;
  if (player && glm::distance(enemy.position, *player) < 220 && clearSight(room, enemy, *player, doors, 3)) {
    // Both entrance idle objects replace themselves with an alerted objEnemyMeleeStationary.
    enemy.kind = EnemyKind::Stationary;
    enemy.weapon = WeaponKind::Club;
    enemy.ammo = 24;
    enemy.mode = EnemyMode::Charge;
    enemy.frame = randomBetween(random, 0, 1000);
    enemy.checkDelay = 15;
  }
}

void stopPath(EnemyState& enemy) {
  enemy.path.clear();
  enemy.waypoint = 0;
}

bool startPath(const WalkRoom& room, EnemyState& enemy, glm::vec2 target, EnemyMode mode) {
  enemy.path = room.navigation.path(enemy.position, target);
  enemy.pathGoal = target;
  enemy.waypoint = 0;
  enemy.mode = mode;
  enemy.checkDelay = 20;
  enemy.speed = 2;
  return !enemy.path.empty();
}

enum class PathProgress { Moving, Arrived, Blocked };

PathProgress followPath(const WalkRoom& room, EnemyState& enemy) {
  while (enemy.waypoint < enemy.path.size() && glm::distance(enemy.position, enemy.path[enemy.waypoint]) < 0.05F) {
    ++enemy.waypoint;
  }
  if (enemy.waypoint == enemy.path.size()) {
    stopPath(enemy);
    enemy.speed = 0;
    return PathProgress::Arrived;
  }
  const auto delta = enemy.path[enemy.waypoint] - enemy.position;
  const auto distance = glm::length(delta);
  const auto previousDirection = enemy.direction;
  enemy.direction = facing(delta);
  enemy.speed = 2;
  const auto movement = delta / distance * std::min(2.0F, distance);
  if (moveEnemy(room, enemy, movement)) return PathProgress::Moving;
  // A diagonal body rotation can be wider than the grid margin at a door jamb.
  // Try a cardinal correction with its matching body orientation before replanning.
  for (const auto axis : {glm::vec2(movement.x, 0), glm::vec2(0, movement.y)}) {
    if (glm::length(axis) < 0.001F) continue;
    enemy.direction = facing(axis);
    if (moveEnemy(room, enemy, axis)) return PathProgress::Moving;
  }
  enemy.direction = previousDirection;
  return PathProgress::Blocked;
}

void startSearch(EnemyState& enemy) {
  stopPath(enemy);
  enemy.mode = EnemyMode::Search;
  enemy.speed = 0;
  enemy.frame = 0;
  enemy.attacking = false;
  enemy.alertDelay = -1;
  enemy.checkDelay = 20;
}

void resumePost(const WalkRoom& room, EnemyState& enemy) {
  stopPath(enemy);
  enemy.alertDelay = -1;
  enemy.attacking = false;
  enemy.frame = 0;
  if (enemy.kind == EnemyKind::Stationary) {
    if (glm::distance(enemy.position, enemy.spawn) > 4 &&
        startPath(room, enemy, enemy.spawn, EnemyMode::Return)) return;
    enemy.mode = EnemyMode::Standby;
    enemy.speed = 0;
    enemy.direction = enemy.startDirection;
  } else {
    enemy.mode = EnemyMode::Patrol;
    enemy.speed = 1;
  }
}

void startCharge(EnemyState& enemy) {
  stopPath(enemy);
  if (enemy.mode == EnemyMode::Search) enemy.frame = 0;
  enemy.mode = EnemyMode::Charge;
  enemy.alertDelay = -1;
}

void startAttack(EnemyState& enemy) {
  enemy.attacking = true;
  enemy.frame = 1;
  enemy.attackReload = 30;
}

void advanceAttack(const WalkRoom& room, EnemyState& enemy) {
  enemy.frame += enemy.speed > 0 ? enemy.speed * 0.1F : 1.0F;
  if (enemy.frame >= static_cast<float>(room.enemyAssets.art(enemy.sprite()).frames.size())) {
    enemy.attacking = false;
    enemy.frame = 0;
    enemy.scaleY = -enemy.scaleY;
  }
}

void charge(const WalkRoom& room, EnemyState& enemy, glm::vec2 player) {
  const auto delta = player - enemy.position;
  const auto distance = glm::length(delta);
  if (distance > 12) {
    // scrAttack uses motion_add with acceleration 0.5 and a speed cap of 3.
    auto velocity = enemy.speed * directionVector(enemy.direction) + delta / distance * 0.5F;
    const auto length = glm::length(velocity);
    if (length > 3) velocity *= 3 / length;
    enemy.speed = std::min(3.0F, length);
    if (length > 0) enemy.direction = facing(velocity);
  } else {
    enemy.speed = std::max(0.0F, enemy.speed - 0.25F);
    if (distance > 0) enemy.direction = turnToward(enemy.direction, facing(delta), 10);
  }
  // The enclosing object Step and the melee script both decrement reload.
  if (enemy.attackReload > 0) --enemy.attackReload;
  else if (distance < 18) startAttack(enemy);
  if (enemy.speed > 0 && !moveEnemy(room, enemy, enemy.speed * directionVector(enemy.direction))) enemy.speed = 0;
}

void stepMelee(const WalkRoom& room, EnemyState& enemy, std::optional<glm::vec2> player,
               const std::vector<DoorState>& doors) {
  if (enemy.attackReload > 0) --enemy.attackReload;
  if (enemy.checkDelay > 0) --enemy.checkDelay;

  if (!player && enemy.attacking) {
    enemy.speed = 0;
    advanceAttack(room, enemy);
    if (!enemy.attacking) resumePost(room, enemy);
    return;
  }
  if (!player && enemy.alerted()) resumePost(room, enemy);
  if (enemy.mode == EnemyMode::Standby && enemy.checkDelay == 0 &&
      glm::distance(enemy.position, enemy.spawn) > 4) {
    resumePost(room, enemy);
    if (enemy.mode == EnemyMode::Standby) enemy.checkDelay = 20;
  }
  if (player && !enemy.alerted() && enemy.checkDelay == 0) {
    enemy.checkDelay = 30;
    const auto distance = glm::distance(enemy.position, *player);
    if (distance < 220 || enemy.speed > 0) {
      const auto sight = look(room, enemy, *player, doors);
      if (sight == Sight::Clear && enemy.alertDelay < 0) enemy.alertDelay = 15;
      if (sight == Sight::ThroughFurniture) {
        if (!startPath(room, enemy, *player, EnemyMode::Navigate)) startSearch(enemy);
      }
    }
  }
  if (player && enemy.alertDelay > 0 && --enemy.alertDelay == 0) startCharge(enemy);

  if (enemy.mode == EnemyMode::Charge && player) {
    if (look(room, enemy, *player, doors) != Sight::Clear) {
      if (!startPath(room, enemy, *player, EnemyMode::Navigate)) startSearch(enemy);
    } else {
      charge(room, enemy, *player);
    }
  }
  if (enemy.mode == EnemyMode::Navigate && player) {
    if (enemy.checkDelay == 0) {
      enemy.checkDelay = 20;
      if (look(room, enemy, *player, doors) == Sight::Clear) {
        startCharge(enemy);
        enemy.speed = 2;
        enemy.direction = facing(*player - enemy.position);
      } else if (glm::distance(enemy.pathGoal, *player) > NavigationGrid::cellSize) {
        if (!startPath(room, enemy, *player, EnemyMode::Navigate)) startSearch(enemy);
      }
    }
    if (enemy.mode == EnemyMode::Navigate) {
      const auto progress = followPath(room, enemy);
      if (progress == PathProgress::Arrived) {
        if (look(room, enemy, *player, doors) == Sight::Clear) startCharge(enemy);
        else startSearch(enemy);
      }
      if (progress == PathProgress::Blocked && !startPath(room, enemy, *player, EnemyMode::Navigate)) startSearch(enemy);
    }
  }

  if (enemy.mode == EnemyMode::Return) {
    if (followPath(room, enemy) != PathProgress::Moving) {
      stopPath(enemy);
      enemy.mode = EnemyMode::Standby;
      enemy.speed = 0;
      enemy.direction = enemy.startDirection;
    }
  }
  if (enemy.mode == EnemyMode::Patrol) {
    enemy.speed = 1;
    enemy.direction = std::round(enemy.direction * 0.1F) * 10;
    const auto ahead = enemy.position + 8.0F * directionVector(enemy.direction);
    if (!freePosition(room, enemyShape(room, enemy, ahead)) ||
        std::abs(std::remainder(enemy.direction, 90.0F)) > 0.01F) enemy.direction += 10;
    moveEnemy(room, enemy, directionVector(enemy.direction));
  }
  if (enemy.mode == EnemyMode::Standby) enemy.speed = 0;

  if (enemy.attacking) {
    advanceAttack(room, enemy);
  } else if (enemy.mode == EnemyMode::Search) {
    enemy.frame += enemy.kind == EnemyKind::Stationary ? 0.15F : 0.2F;
    if (enemy.frame >= static_cast<float>(room.enemyAssets.art(enemy.sprite()).frames.size())) resumePost(room, enemy);
  } else if (enemy.speed > 0) {
    animate(room, enemy, enemy.speed * 0.1F);
  }
}

void stepUnarmed(const WalkRoom& room, EnemyState& enemy, std::optional<glm::vec2> player,
                 const std::vector<DoorState>& doors, std::vector<WeaponDrop>& weapons) {
  auto nearest = weapons.end();
  float nearestDistance = 220;
  for (auto it = weapons.begin(); it != weapons.end(); ++it) {
    if (it->speed > 0) continue;
    const auto distance = glm::distance(enemy.position, it->position);
    if (distance < nearestDistance && clearSight(room, enemy, it->position, doors, 4)) {
      nearest = it;
      nearestDistance = distance;
    }
  }
  if (nearest != weapons.end()) {
    enemy.mode = EnemyMode::SeekWeapon;
    enemy.direction = facing(nearest->position - enemy.position);
    enemy.speed = 2;
    moveEnemy(room, enemy, enemy.speed * directionVector(enemy.direction));
    animate(room, enemy, 0.2F);
    if (glm::distance(enemy.position, nearest->position) < 8) {
      enemy.weapon = nearest->kind;
      enemy.ammo = nearest->ammo;
      enemy.kind = EnemyKind::Mobile;
      enemy.mode = EnemyMode::Patrol;
      weapons.erase(nearest);
    }
  } else if (player && glm::distance(enemy.position, *player) < 64) {
    enemy.mode = EnemyMode::Flee;
    enemy.direction = facing(*player - enemy.position);
    enemy.speed = 1;
    moveEnemy(room, enemy, -directionVector(enemy.direction));
    animate(room, enemy, 0.1F);
  } else {
    enemy.mode = EnemyMode::Idle;
    enemy.speed = 0;
  }
}

void stepWeapons(const WalkRoom& room, const std::vector<DoorState>& doors, std::vector<WeaponDrop>& weapons) {
  for (auto& weapon : weapons) {
    if (weapon.speed <= 0) continue;
    weapon.angle += weapon.speed * 5 * weapon.spin;
    const auto delta = weapon.speed * directionVector(weapon.direction);
    const auto target = weapon.position + delta;
    const auto blocked = [&](glm::vec2 position) {
      const auto shape = collisionShape(room.enemyAssets.weaponMask, position, weapon.angle);
      if (!freePosition(room, shape)) return true;
      for (std::size_t index = 0; index < doors.size(); ++index) {
        if (overlaps(shape, doors[index].shape(room.doors[index]))) return true;
      }
      return false;
    };
    if (blocked(target)) {
      // objWeaponThrow uses a simple collision bounce followed by speed *= 0.6.
      const bool blockedX = blocked(weapon.position + glm::vec2(delta.x, 0));
      const bool blockedY = blocked(weapon.position + glm::vec2(0, delta.y));
      const auto reflected = glm::vec2(blockedX || !blockedY ? -delta.x : delta.x,
                                      blockedY || !blockedX ? -delta.y : delta.y);
      weapon.direction = facing(reflected);
      weapon.speed *= 0.6F;
    } else {
      weapon.position = target;
    }
    weapon.speed = std::max(0.0F, weapon.speed - 0.1F);
  }
}

}

EnemySprite EnemyState::sprite() const {
  if (knockedOut) return EnemySprite::KnockedOut;
  if (kind == EnemyKind::Pee) return EnemySprite::Pee;
  if (kind == EnemyKind::Smoke) return EnemySprite::Smoke;
  if (kind == EnemyKind::Briefcase) return EnemySprite::Briefcase;
  switch (weapon) {
    case WeaponKind::Club: return attacking ? EnemySprite::AttackClub :
        mode == EnemyMode::Search ? EnemySprite::SearchClub : EnemySprite::Club;
    case WeaponKind::Pipe: return attacking ? EnemySprite::AttackPipe :
        mode == EnemyMode::Search ? EnemySprite::SearchPipe : EnemySprite::Pipe;
    case WeaponKind::Bat: return attacking ? EnemySprite::AttackBat :
        mode == EnemyMode::Search ? EnemySprite::SearchBat : EnemySprite::Bat;
    case WeaponKind::Knife: return attacking ? EnemySprite::AttackKnife :
        mode == EnemyMode::Search ? EnemySprite::SearchKnife : EnemySprite::Knife;
    case WeaponKind::None: return EnemySprite::Unarmed;
  }
  return EnemySprite::Unarmed;
}

EnemyState spawnEnemy(const EnemySpawn& spawn, std::mt19937& random) {
  EnemyState enemy{spawn.kind, spawn.position, spawn.position};
  if (spawn.direction) enemy.direction = *spawn.direction;
  else if (spawn.kind == EnemyKind::Briefcase) enemy.direction = randomBetween(random, 260, 280);
  else if (spawn.kind == EnemyKind::Smoke || spawn.kind == EnemyKind::Stationary) {
    enemy.direction = randomBetween(random, 0, 360);
  }
  enemy.startDirection = enemy.direction;
  if (spawn.kind == EnemyKind::Mobile) {
    enemy.weapon = static_cast<WeaponKind>(randomInt(random, 2, 5));
    enemy.ammo = 24;
    enemy.speed = 1;
    enemy.mode = EnemyMode::Patrol;
  } else if (spawn.kind == EnemyKind::Stationary) {
    // The Room Start event of objEnemyMeleeStationary chooses a melee weapon and clears ammo.
    enemy.weapon = static_cast<WeaponKind>(randomInt(random, 2, 5));
    enemy.ammo = 0;
    enemy.mode = EnemyMode::Standby;
  }
  if (spawn.kind == EnemyKind::Pee || spawn.kind == EnemyKind::Mobile ||
      spawn.kind == EnemyKind::Stationary) enemy.frame = randomBetween(random, 0, 1000);
  enemy.checkDelay = randomInt(random, 0, isIdle(enemy) ? 9 : 29);
  if (spawn.kind == EnemyKind::Smoke) enemy.smokeDelay = randomInt(random, 10, 109);
  return enemy;
}

std::optional<EnemyHit> stepEnemies(const WalkRoom& room, std::optional<glm::vec2> player,
                                  std::vector<DoorState>& doors, std::vector<EnemyState>& enemies,
                                  std::vector<WeaponDrop>& weapons, std::mt19937& random, bool lethal) {
  std::optional<EnemyHit> hit;
  stepWeapons(room, doors, weapons);
  for (auto& enemy : enemies) {
    if (!enemy.active) continue;
    if (enemy.knockedOut) {
      stepKnockedOut(room, enemy);
      continue;
    }
    // objESubwayStatic has its own encounter and does not inherit objEnemy.
    if (enemy.kind == EnemyKind::Briefcase) continue;
    if (isIdle(enemy)) stepIdle(room, enemy, player, doors, random);
    else if (enemy.kind == EnemyKind::Unarmed) stepUnarmed(room, enemy, player, doors, weapons);
    else stepMelee(room, enemy, player, doors);

    const auto shape = enemyShape(room, enemy, enemy.position);
    for (std::size_t index = 0; index < doors.size(); ++index) {
      if (doors[index].contactEnemy(room.doors[index], enemy.position, shape) == DoorState::EnemyContact::KnockedOut) {
        knockOut(enemy, room.doors[index], doors[index], weapons, random);
        break;
      }
    }
    if (player && !enemy.knockedOut && enemy.mode == EnemyMode::Charge && enemy.weapon != WeaponKind::None) {
      // objEnemyMelee and objEnemyMeleeStationary check their body mask at the current
      // position and eight pixels ahead after the melee step. A confirmed contact kills.
      const auto playerShape = collisionShape(room.playerMask, *player);
      const auto ahead = enemy.position + 8.0F * directionVector(enemy.direction);
      if (overlaps(enemyShape(room, enemy, enemy.position), playerShape) ||
          overlaps(enemyShape(room, enemy, ahead), playerShape)) {
        if (!enemy.attacking) startAttack(enemy);
        enemy.speed = 0;
        if (!hit) hit = EnemyHit{enemy.weapon, enemy.position};
        if (lethal) player.reset();
      }
    }
  }
  return hit;
}

}
