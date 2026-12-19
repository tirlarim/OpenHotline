#include "Water.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"

#include <algorithm>

namespace openhotline {
namespace {

constexpr f32 waterSpeed = 8;

void splash(WalkRoomState& state, glm::vec2 position) {
  addPuddle(state.effects, position);
  for (i32 index = 0; index < 4; ++index) addSteam(state.effects, position);
}

void scald(EnemyState& enemy, const WaterDrop& drop, WalkRoomState& state) {
  auto& random = state.random;
  dropEnemyWeapon(enemy, state.weapons, random, randomBetween(random, 0, 360), randomBetween(random, 2, 3));
  killEnemy(enemy, EnemySprite::DeadScalded, 0, drop.direction, 1);
  if (!std::ranges::contains(state.sounds, Sound::Scald)) state.sounds.push_back(Sound::Scald);
  addPuddle(state.effects, drop.position);
  for (i32 index = 0; index < 5; ++index) addSteam(state.effects, enemy.position, randomBetween(random, 1, 2));
}

}

void pourWater(const WalkRoom& room, glm::vec2 player, f32 direction, WalkRoomState& state) {
  auto& random = state.random;
  const EnemyEnvironment world{room, room.geometry(state), state.doors};
  const auto drops = randomInt(random, 3, 4);
  for (i32 index = 0; index < drops; ++index) {
    auto place = player + 11.0F * directionVector(direction) + glm::vec2(randomBetween(random, -2, 2), randomBetween(random, -2, 2));
    for (i32 pixel = 0; pixel < 10; ++pixel) {
      const auto next = place + directionVector(direction);
      if (!clearOfWalls(world, collisionShape(room.enemyAssets.waterMask, next, direction))) break;
      place = next;
    }
    state.water.push_back({place, place, directionOf(place - player), randomBetween(random, 70, 97), static_cast<usize>(randomInt(random, 0, 4)) * 2});
  }
}

void stepWater(const WalkRoom& room, WalkRoomState& state) {
  if (state.water.empty()) return;
  const EnemyEnvironment world{room, room.geometry(state), state.doors};
  for (auto& drop : state.water) drop.previous = drop.position;
  std::erase_if(state.water, [&](WaterDrop& drop) {
    // Two halves of a step are shorter than a thin wall.
    for (i32 half = 0; half < 2; ++half) {
      drop.position += waterSpeed * 0.5F * directionVector(drop.direction);
      const auto shape = collisionShape(room.enemyAssets.waterMask, drop.position, drop.direction);
      const bool glass = std::ranges::any_of(room.glass, [&](const GlassPanel& panel) { return overlaps(shape, panel.bounds); });
      if (glass || !clearOfWalls(world, shape)) {
        splash(state, drop.position);
        return true;
      }
      for (auto& enemy : state.enemies) {
        if (!combatTarget(enemy) || enemy.kind == EnemyKind::Dog || !overlaps(shape, enemyShape(room, enemy, enemy.position))) continue;
        scald(enemy, drop, state);
        return true;
      }
    }
    drop.range -= waterSpeed;
    if (drop.range <= 0) {
      splash(state, drop.position);
      return true;
    }
    if (chance(state.effects, 6)) addSteam(state.effects, drop.position);
    return false;
  });
}

}
