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
  return collisionShape(room.enemyAssets.art(enemy.sprite()).mask, position, enemy.direction);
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
  enemy.alert = false;
  enemy.alertDelay = -1;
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
  enemy.direction -= 180;
  enemy.frame = 0;
  enemy.checkDelay = 0;
  if (!freePosition(room, enemyShape(room, enemy, enemy.position))) enemy.position = enemy.spawn;
}

void stepIdle(const WalkRoom& room, EnemyState& enemy, glm::vec2 player,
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
  if (glm::distance(enemy.position, player) < 220 && clearSight(room, enemy, player, doors, 3)) {
    // Both entrance idle objects replace themselves with an alerted objEnemyMeleeStationary.
    enemy.kind = EnemyKind::Stationary;
    enemy.weapon = WeaponKind::Club;
    enemy.ammo = 24;
    enemy.alert = true;
    enemy.frame = randomBetween(random, 0, 1000);
    enemy.checkDelay = 15;
  }
}

void stepMelee(const WalkRoom& room, EnemyState& enemy, glm::vec2 player,
               const std::vector<DoorState>& doors) {
  const auto delta = player - enemy.position;
  const auto distance = glm::length(delta);
  if (!enemy.alert) {
    if (enemy.checkDelay > 0) {
      --enemy.checkDelay;
    } else {
      enemy.checkDelay = 30;
      if (distance < 220 && clearSight(room, enemy, player, doors, 4) && enemy.alertDelay < 0) {
        enemy.alertDelay = 15;
      }
    }
    if (enemy.alertDelay > 0 && --enemy.alertDelay == 0) enemy.alert = true;
  }

  if (enemy.alert) {
    if (distance > 12) {
      enemy.direction = turnToward(enemy.direction, facing(delta), 10);
      enemy.speed = std::min(3.0F, enemy.speed + 0.5F);
    } else {
      enemy.speed = std::max(0.0F, enemy.speed - 0.25F);
    }
  } else if (enemy.kind == EnemyKind::Mobile) {
    enemy.speed = 1;
    enemy.direction = std::round(enemy.direction * 0.1F) * 10;
    const auto ahead = enemy.position + 8.0F * directionVector(enemy.direction);
    if (!freePosition(room, enemyShape(room, enemy, ahead)) ||
        std::abs(std::remainder(enemy.direction, 90.0F)) > 0.01F) enemy.direction += 10;
  } else {
    enemy.speed = 0;
  }
  if (enemy.speed > 0 && moveEnemy(room, enemy, enemy.speed * directionVector(enemy.direction))) {
    animate(room, enemy, enemy.speed * 0.1F);
  }
}

void stepUnarmed(const WalkRoom& room, EnemyState& enemy, glm::vec2 player,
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
    enemy.direction = facing(nearest->position - enemy.position);
    enemy.speed = 2;
    moveEnemy(room, enemy, enemy.speed * directionVector(enemy.direction));
    animate(room, enemy, 0.2F);
    if (glm::distance(enemy.position, nearest->position) < 8) {
      enemy.weapon = nearest->kind;
      enemy.ammo = nearest->ammo;
      enemy.kind = EnemyKind::Mobile;
      weapons.erase(nearest);
    }
  } else if (glm::distance(enemy.position, player) < 64) {
    enemy.direction = facing(player - enemy.position);
    enemy.speed = 1;
    moveEnemy(room, enemy, -directionVector(enemy.direction));
    animate(room, enemy, 0.1F);
  } else {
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
    case WeaponKind::Club: return EnemySprite::Club;
    case WeaponKind::Pipe: return EnemySprite::Pipe;
    case WeaponKind::Bat: return EnemySprite::Bat;
    case WeaponKind::Knife: return EnemySprite::Knife;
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
  if (spawn.kind == EnemyKind::Mobile) {
    enemy.weapon = static_cast<WeaponKind>(randomInt(random, 2, 5));
    enemy.ammo = 24;
    enemy.speed = 1;
  } else if (spawn.kind == EnemyKind::Stationary) {
    enemy.weapon = WeaponKind::Club;
    enemy.ammo = 24;
  }
  if (spawn.kind == EnemyKind::Pee || spawn.kind == EnemyKind::Mobile ||
      spawn.kind == EnemyKind::Stationary) enemy.frame = randomBetween(random, 0, 1000);
  enemy.checkDelay = randomInt(random, 0, isIdle(enemy) ? 9 : 29);
  if (spawn.kind == EnemyKind::Smoke) enemy.smokeDelay = randomInt(random, 10, 109);
  return enemy;
}

void stepEnemies(const WalkRoom& room, glm::vec2 player, std::vector<DoorState>& doors,
                 std::vector<EnemyState>& enemies, std::vector<WeaponDrop>& weapons,
                 std::mt19937& random) {
  stepWeapons(room, doors, weapons);
  for (auto& enemy : enemies) {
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
  }
}

}
