#include "Gunfire.hpp"

#include "Angles.hpp"
#include "WalkRoom.hpp"

#include <algorithm>

namespace openhotline {
namespace {

f32 randomBetween(std::mt19937& random, f32 minimum, f32 maximum) {
  return minimum == maximum ? minimum : std::uniform_real_distribution<f32>(minimum, maximum)(random);
}

bool touchesWall(const WalkRoom& room, const WalkRoomState& state, const CollisionShape& shape) {
  const auto bounds = enclosingBox(shape);
  const auto& camera = room.scenery.camera;
  if (bounds.left < 0 || bounds.top < 0 || bounds.right > static_cast<f32>(camera.width) ||
      bounds.bottom > static_cast<f32>(camera.height)) return true;
  return std::ranges::any_of(room.geometry(state).obstacles, [&](const CollisionBox& box) { return overlaps(shape, box); });
}

void addPellets(WalkRoomState& state, const Gun& gun, glm::vec2 muzzle, f32 direction) {
  for (i32 pellet = 0; pellet < gun.pellets; ++pellet) {
    const auto angle = direction + randomBetween(state.random, -gun.spread, gun.spread);
    const auto speed = randomBetween(state.random, gun.slowest, gun.fastest);
    state.bullets.push_back({muzzle, muzzle, muzzle, angle, speed});
  }
}

}

const Gun* playerGun(WeaponKind weapon) {
  static constexpr Gun rifle{1, 3, 16, 16, 2, 12, 3, Sound::Rifle};
  static constexpr Gun shotgun{8, 6, 12, 16, 30, 20, 5, Sound::Shotgun};
  static constexpr Gun doubleBarrel{16, 10, 10, 16, 8, 25, 7, Sound::DoubleBarrel};
  switch (weapon) {
    case WeaponKind::Rifle: return &rifle;
    case WeaponKind::Shotgun: return &shotgun;
    case WeaponKind::DoubleBarrel: return &doubleBarrel;
    default: return nullptr;
  }
}

void breakGlass(const WalkRoom& room, WalkRoomState& state, const CollisionShape& shape, f32 vertical) {
  for (usize index = 0; index < room.glass.size(); ++index) {
    if (state.brokenGlass[index] || !overlaps(shape, room.glass[index].bounds)) continue;
    state.brokenGlass[index] = true;
    room.updateGeometry(state);
    state.sounds.push_back(Sound::Glass);
    shatterGlass(state.effects, room.glass[index].bounds, vertical);
  }
}

void fireGun(const WalkRoom& room, WeaponKind weapon, glm::vec2 player, f32 direction, f32 side, WalkRoomState& state) {
  const auto& gun = *playerGun(weapon);
  shakeCamera(state.effects, gun.shake);
  state.sounds.push_back(gun.sound);
  // The double-barrelled shotgun keeps its shells.
  if (weapon != WeaponKind::DoubleBarrel) {
    ejectShell(state.effects, weapon == WeaponKind::Rifle ? EffectSprite::RifleShell : EffectSprite::Shell,
               player + 5.0F * directionVector(direction - 5 * side), direction - 90 * side);
  }

  const auto muzzle = collisionShape(room.enemyAssets.bulletMask, player + 12.0F * directionVector(direction), direction);
  breakGlass(room, state, muzzle, directionVector(direction).y);
  auto blocked = touchesWall(room, state, muzzle);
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
  const auto offset = weapon == WeaponKind::DoubleBarrel ? 10.0F : 7.0F;
  addPellets(state, gun, player + 16.0F * directionVector(direction - offset), direction);
}

}
