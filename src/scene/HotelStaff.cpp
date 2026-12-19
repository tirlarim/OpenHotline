#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"

#include <glm/geometric.hpp>

#include <algorithm>

// The people of the hotel: waiters with a gun under the tray, guests who give up, and the guards at the door.
namespace openhotline {
namespace {

// What falls out of his hands breaks after this many steps.
constexpr i32 breakDelay = 15;

void serve(const EnemyEnvironment& world, EnemyState& waiter, std::mt19937& random) {
  if (waiter.turnDelay > 0) {
    --waiter.turnDelay;
  } else {
    waiter.turnDelay = randomInt(random, 100, 399);
    waiter.direction = randomBetween(random, 0, 360);
    waiter.speed = static_cast<f32>(randomInt(random, 0, 1));
  }
  if (waiter.speed == 0) return;
  auto velocity = directionVector(waiter.direction);
  // He stays in the restaurant, so a door is a wall for him.
  const auto blocked = [&](glm::vec2 move) {
    const auto shape = enemyShape(world.room, waiter, waiter.position + 4.0F * move);
    if (!freePosition(world, shape)) return true;
    for (usize door = 0; door < world.doors.size(); ++door) {
      if (overlaps(shape, world.doors[door].shape(world.room.doors[door]))) return true;
    }
    return false;
  };
  if (blocked({velocity.x, 0})) velocity.x = -velocity.x;
  if (blocked({0, velocity.y})) velocity.y = -velocity.y;
  waiter.direction = directionOf(velocity);
  if (!blocked(velocity)) moveEnemy(world, waiter, velocity);
  animate(world.room, waiter, 0.15F);
}

}

bool isGuest(EnemyKind kind) {
  return kind == EnemyKind::EatingGuest || kind == EnemyKind::CallingGuest || kind == EnemyKind::ToiletGuest;
}

void drawGun(EnemyState& enemy) {
  enemy.kind = EnemyKind::Gunman;
  enemy.weapon = WeaponKind::Rifle;
  enemy.ammo = magazine(enemy.weapon);
  enemy.attackReload = 13;
  enemy.mode = EnemyMode::Charge;
  enemy.frame = 0;
  enemy.checkDelay = 15;
}

void stepDoorman(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player) {
  if (enemy.checkDelay > 0) {
    --enemy.checkDelay;
    return;
  }
  enemy.checkDelay = 15;
  if (player && glm::distance(enemy.position, *player) < 220 && clearSight(world, enemy, *player, 3)) drawGun(enemy);
}

void stepGuest(const EnemyEnvironment& world, EnemyState& guest, std::optional<glm::vec2> player) {
  const auto last = static_cast<f32>(world.room.enemyAssets.art(guest.sprite()).frames.size() - 1);
  if (guest.mode == EnemyMode::Surrender) {
    guest.frame = std::min(last, guest.frame + 0.2F);
    return;
  }
  animate(world.room, guest, guest.kind == EnemyKind::CallingGuest ? 0.05F : 0.1F);
  if (!player || look(world, guest, *player) == Sight::Blocked) return;
  guest.mode = EnemyMode::Surrender;
  guest.frame = 0;
}

void stepWaiter(const EnemyEnvironment& world, EnemyState& waiter, std::optional<glm::vec2> player, WalkRoomState& state) {
  constexpr f32 spread = 5;
  if (waiter.mode != EnemyMode::Aim) {
    serve(world, waiter, state.random);
    if (waiter.checkDelay > 0) {
      --waiter.checkDelay;
      return;
    }
    waiter.checkDelay = 30;
    if (!player || look(world, waiter, *player) == Sight::Blocked) return;
    const auto aside = waiter.direction - 65;
    dropCrockery(state.effects, waiter.tray, waiter.position + 7.0F * directionVector(aside), aside);
    state.sounds.push_back(Sound::PickUp);
    waiter.mode = EnemyMode::Aim;
    waiter.speed = 0;
    waiter.frame = 0;
    waiter.attackReload = 12;
    waiter.recovery = breakDelay;
    return;
  }
  if (waiter.recovery > 0 && --waiter.recovery == 0) state.sounds.push_back(waiter.tray ? Sound::WallHit : Sound::Glass);
  if (!player || look(world, waiter, *player) == Sight::Blocked) return;
  waiter.direction = turnToward(waiter.direction, directionOf(*player - waiter.position), 10);
  if (waiter.attackReload > 0) {
    --waiter.attackReload;
    return;
  }
  if (waiter.ammo == 0) return;
  --waiter.ammo;
  waiter.attackReload = 2;
  const auto muzzle = waiter.position + 24.0F * directionVector(waiter.direction);
  const auto aim = waiter.direction + randomBetween(state.random, -spread, spread);
  state.bullets.push_back({muzzle, muzzle, muzzle, aim, 12, true});
  // Several waiters together are not louder than one.
  if (!std::ranges::contains(state.sounds, Sound::Uzi)) state.sounds.push_back(Sound::Uzi);
}

}
