#include "Gunfire.hpp"
#include "Angles.hpp"
#include "Room.hpp"
#include <algorithm>

namespace oh {
namespace {

f32 randomBetween(std::mt19937& random, f32 minimum, f32 maximum) {
  return minimum == maximum ? minimum : std::uniform_real_distribution<f32>(minimum, maximum)(random);
}

EffectSprite shellOf(WeaponKind weapon) {
  return weapon == WeaponKind::Rifle ? EffectSprite::RifleShell : 
         weapon == WeaponKind::Shotgun ? EffectSprite::Shell : EffectSprite::PistolShell;
}

void addPellets(RoomState& state, const Gun& gun, glm::vec2 muzzle, f32 direction, bool hostile) {
  for (i32 pellet = 0; pellet < gun.pellets; ++pellet) {
    const auto angle = direction + randomBetween(state.random, -gun.spread, gun.spread);
    const auto speed = randomBetween(state.random, gun.slowest, gun.fastest);
    state.bullets.push_back({muzzle, muzzle, muzzle, angle, speed, hostile});
  }
}

}

const Gun* playerGun(WeaponKind weapon) {
  static constexpr Gun rifle{1, 3, 16, 16, 2, 12, 3, Sound::Rifle};
  static constexpr Gun shotgun{8, 6, 12, 16, 30, 20, 5, Sound::Shotgun};
  static constexpr Gun doubleBarrel{16, 10, 10, 16, 8, 25, 7, Sound::DoubleBarrel};
  static constexpr Gun pistol{1, 3, 16, 16, 10, 12, 2, Sound::Silencer};
  static constexpr Gun uzi{1, 5, 16, 16, 1, 12, 3, Sound::Uzi, 20, 16, 1};
  static constexpr Gun submachineGun{1, 5, 16, 16, 2, 12, 3, Sound::SubmachineGun, 20, 16, 1};
  static constexpr Gun silencedUzi{1, 5, 16, 16, 2, 12, 3, Sound::Silencer, 20, 16, 1};
  switch (weapon) {
    case WeaponKind::Rifle: return &rifle;
    case WeaponKind::Shotgun: return &shotgun;
    case WeaponKind::DoubleBarrel: return &doubleBarrel;
    case WeaponKind::Pistol: return &pistol;
    case WeaponKind::Uzi: return &uzi;
    case WeaponKind::SubmachineGun: return &submachineGun;
    case WeaponKind::SilencedUzi: return &silencedUzi;
    default: return nullptr;
  }
}

const Gun* enemyGun(WeaponKind weapon) {
  static constexpr Gun rifle{1, 10, 12, 16, 5, 10, 3, Sound::EnemyRifle};
  static constexpr Gun shotgun{8, 6, 12, 16, 60, 20, 6, Sound::Shotgun};
  static constexpr Gun doubleBarrel{16, 10, 12, 16, 15, 20, 6, Sound::Shotgun};
  static constexpr Gun pistol{1, 3, 16, 16, 10, 12, 2, Sound::Silencer};
  switch (weapon) {
    case WeaponKind::Rifle: return &rifle;
    case WeaponKind::Shotgun: return &shotgun;
    case WeaponKind::DoubleBarrel: return &doubleBarrel;
    case WeaponKind::Pistol: return &pistol;
    default: return nullptr;
  }
}

bool stopsBullet(const Room& room, const RoomState& state, const CollisionShape& shape) {
  const auto bounds = enclosingBox(shape);
  const auto area = room.ground();
  if (bounds.left < area.left || bounds.top < area.top || bounds.right > area.right || bounds.bottom > area.bottom) return true;
  const auto geometry = room.geometry(state);
  return geometry.collisions.overlapsAny(shape, [&](usize obstacle) {
    const auto& box = geometry.obstacles[obstacle];
    return room.obstructs(box, shape) && !std::ranges::contains(room.thinWalls, box);
  });
}

bool breakGlass(const Room& room, RoomState& state, const CollisionShape& shape, glm::vec2 along) {
  bool broke = false;
  for (usize index = 0; index < room.glass.size(); ++index) {
    if (state.brokenGlass[index] || !overlaps(shape, room.glass[index].bounds)) continue;
    state.brokenGlass[index] = true;
    state.sounds.push_back(Sound::Glass);
    shatterGlass(state.effects, room.glass[index].bounds, along);
    broke = true;
  }
  return broke;
}

void burstAquarium(const Room& room, RoomState& state, const CollisionShape& shape) {
  for (usize index = 0; index < room.aquariums.size(); ++index) {
    if (state.aquariumBursts[index] || !overlaps(shape, room.aquariums[index].bounds)) continue;
    state.aquariumBursts[index] = 0;
    state.sounds.push_back(Sound::Glass);
    shakeCamera(state.effects, 2);
    const auto& tank = room.aquariums[index].intact.front();
    spillAquarium(state.effects, tank.position, tank.rotation);
  }
}

void fireGun(const Room& room, WeaponKind weapon, glm::vec2 player, f32 direction, f32 side, RoomState& state,
             bool shielded) {
  const auto& gun = *playerGun(weapon);
  if (!shielded) shakeCamera(state.effects, gun.shake);
  state.sounds.push_back(gun.sound);
  // The double-barrelled shotgun keeps its shells.
  if (weapon != WeaponKind::DoubleBarrel) {
    ejectShell(state.effects, shellOf(weapon), player + gun.ejector * directionVector(direction - 5 * side), direction - 90 * side);
  }

  const auto muzzle = collisionShape(room.enemyAssets.bulletMask, player + 12.0F * directionVector(direction), direction);
  breakGlass(room, state, muzzle, directionVector(direction));
  auto blocked = stopsBullet(room, state, muzzle);
  for (usize index = 0; index < state.doors.size(); ++index) {
    auto& door = state.doors[index];
    if (!overlaps(muzzle, door.shape(room.doors[index]))) continue;
    blocked = true;
    // A single bullet does not move a door at the muzzle.
    if (gun.pellets > 1) door.push(room.doors[index], direction, 16);
  }
  if (blocked) {
    hitWall(state.effects, player + 16.0F * directionVector(direction), direction);
    return;
  }
  const auto offset = shielded ? 3.0F : weapon == WeaponKind::DoubleBarrel ? 10.0F : 7.0F;
  addPellets(state, gun, player + gun.muzzle * directionVector(direction - offset), direction, false);
}

void fireAmbusherGun(const EnemyState& enemy, RoomState& state) {
  static constexpr Gun rifle{1, 4, 16, 16, 2, 0, 0, Sound::EnemyRifle};
  state.sounds.push_back(rifle.sound);
  addPellets(state, rifle, enemy.position + 24.0F * directionVector(enemy.direction), enemy.direction, true);
}

void fireEnemyGun(const Room& room, EnemyState& enemy, f32 aim, RoomState& state) {
  const auto& gun = *enemyGun(enemy.weapon);
  --enemy.ammo;
  enemy.attackReload = gun.reload;
  enemy.light = gun.light;
  enemy.recoil = enemy.weapon == WeaponKind::Rifle || enemy.weapon == WeaponKind::Pistol ? 1 : 3;
  shakeCamera(state.effects, gun.shake);
  state.sounds.push_back(gun.sound);
  const auto along = directionVector(aim);
  if (stopsBullet(room, state, collisionShape(room.enemyAssets.weaponMask, enemy.position + 8.0F * along))) {
    hitWall(state.effects, enemy.position + 16.0F * along, aim);
  } else {
    addPellets(state, gun, enemy.position + 26.0F * along, aim, true);
  }
  if (enemy.weapon == WeaponKind::DoubleBarrel) return;
  ejectShell(state.effects, shellOf(enemy.weapon), enemy.position + 5.0F * directionVector(aim - 5 * enemy.scaleY), aim - 90 * enemy.scaleY);
}

}
