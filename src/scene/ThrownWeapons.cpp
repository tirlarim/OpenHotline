#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "Results.hpp"
#include <algorithm>
#include <cmath>

// Weapons that fly through the room, and whom they hit.
namespace oh {

void stepWeapons(const EnemyEnvironment& world, RoomState& state, MissionScore& score) {
  const auto& room = world.room;
  const auto& doors = world.doors;
  auto& weapons = state.weapons;
  auto& random = state.random;
  std::vector<WeaponDrop> drops;
  for (auto& weapon : weapons) {
    if (weapon.speed <= 0) continue;
    weapon.angle += weapon.speed * 5 * weapon.spin;
    const auto delta = weapon.speed * directionVector(weapon.direction);
    const auto blocked = [&](glm::vec2 position) {
      const auto shape = collisionShape(room.enemyAssets.weaponMask, position, weapon.angle);
      if (!clearOfWalls(world, shape)) return true;
      for (usize index = 0; index < doors.size(); ++index) {
        if (overlaps(shape, doors[index].shape(room.doors[index]))) return true;
      }
      return false;
    };
    // Sweep at the GMX collision-line spacing so a fast throw cannot skip a thin obstacle.
    const i32 steps = std::max(1, static_cast<i32>(std::ceil(weapon.speed / 4)));
    const auto movement = delta / static_cast<f32>(steps);
    for (i32 step = 0; step < steps; ++step) {
      const auto target = weapon.position + movement;
      if (blocked(target)) {
        // A door that is not locked swings away from what hits it, as from a shot. The weapon still bounces off it.
        const auto shape = collisionShape(room.enemyAssets.weaponMask, target, weapon.angle);
        for (usize index = 0; index < doors.size(); ++index) {
          if (overlaps(shape, doors[index].shape(room.doors[index]))) state.doors[index].push(room.doors[index], weapon.direction, weapon.speed * 0.5F);
        }
        const bool blockedX = blocked(weapon.position + glm::vec2(movement.x, 0));
        const bool blockedY = blocked(weapon.position + glm::vec2(0, movement.y));
        const auto reflected = glm::vec2(blockedX || !blockedY ? -delta.x : delta.x,
                                        blockedY || !blockedX ? -delta.y : delta.y);
        weapon.direction = directionOf(reflected);
        weapon.speed *= weapon.kind == WeaponKind::ThrowingKnife ? 0.3F : 0.6F;
        state.sounds.push_back(Sound::WallHit);
        break;
      }
      weapon.position = target;
      const auto edge = collisionShape(room.enemyAssets.weaponMask, weapon.position, weapon.angle);
      breakGlass(room, state, edge, delta);
      burstAquarium(room, state, edge);
      if (weapon.speed <= 2.5F) continue;
      const auto shape = collisionShape(room.enemyAssets.weaponHitMasks[weaponSlot(weapon.kind)],
                                        weapon.position, weapon.angle, {1, weapon.scaleY});
      bool impacted = false;
      for (auto& enemy : state.enemies) {
        // Nothing that flies by touches somebody with his hands up.
        if (!combatTarget(enemy) || enemy.kind == EnemyKind::Dog || enemy.mode == EnemyMode::Surrender ||
            !overlaps(shape, enemyShape(room, enemy, enemy.position)) ||
            !lineClear(world, weapon.position, enemy.position)) continue;
        if (enemy.kind == EnemyKind::Brute || enemy.kind == EnemyKind::Chief) {
          weapon.direction = directionOf(weapon.position - enemy.position);
          weapon.speed *= 0.8F;
          impacted = true;
          break;
        }
        const bool armedVictim = armed(enemy);
        const i32 exposure = exposureFactor(state);
        const auto dropDirection = enemy.direction + randomBetween(random, -70, -30);
        // scrEnemyHit always gives an idle man a knife. scrEnemyDieMelee, which Jake's throws call, gives him one of four
        // melee weapons at the entrance of the station and a shotgun or a rifle elsewhere. Idle men have no rounds, so in
        // GMX that gun falls empty. Here it is full, as the gun of a man who has seen the player.
        auto idleWeapon = WeaponKind::Knife;
        if (state.deadlyThrows && room.id == RoomId::StationEntrance) idleWeapon = static_cast<WeaponKind>(randomInt(random, 2, 5));
        else if (state.deadlyThrows) idleWeapon = randomInt(random, 0, 1) == 0 ? WeaponKind::Shotgun : WeaponKind::Rifle;
        dropEnemyWeapon(enemy, drops, random, dropDirection, randomBetween(random, 2, 4), idleWeapon);
        shakeCamera(state.effects, 3);
        const auto loseHat = [&] {
          if (enemy.police) dropHat(state.effects, false, enemy.position, weapon.direction);
        };
        if (weapon.kind == WeaponKind::Knife && std::round(randomBetween(random, 0, 5)) < 4) {
          score.record(armedVictim ? CombatAward::KnifeThrowKillArmedEnemy : CombatAward::KnifeThrowKillUnarmedEnemy,
                       enemy.position, exposure);
          loseHat();
          killEnemy(enemy, EnemySprite::BackCut, randomInt(random, 5, 6), weapon.direction,
                    randomBetween(random, 1.5F, 2.5F));
          spillBlood(state.effects, enemy.position, weapon.direction, {.sprays = 2, .drops = 1, .clouds = 1});
          addBloodCloud(state.effects, weapon.position, weapon.direction - 170, 1, weapon.direction - 170, 0.9F);
          // scrKnifeThrowHits destroys the embedded knife.
          weapon.kind = WeaponKind::None;
          weapon.speed = 0;
          state.sounds.push_back(Sound::Cut);
        } else if (state.deadlyThrows) {
          // The weapon flies on and can hit others.
          const auto direction = directionOf(enemy.position - weapon.position);
          score.record(CombatAward::ThrowKill, enemy.position, exposure);
          loseHat();
          spillBlood(state.effects, enemy.position, direction);
          shakeCamera(state.effects, 7);
          state.sounds.insert(state.sounds.end(), {Sound::Hit, Sound::Punch});
          killEnemy(enemy, EnemySprite::BackBlunt, randomInt(random, 4, 13), direction, randomBetween(random, 1.5F, 2.5F));
          continue;
        } else {
          if (armedVictim) score.record(CombatAward::ThrowKnockout, enemy.position, exposure);
          stunEnemy(enemy, weapon.direction + randomBetween(random, -10, 10), weapon.speed * 0.25F, random);
          state.sounds.push_back(Sound::DoorHit);
          weapon.direction += 180;
          weapon.speed *= 0.8F;
        }
        impacted = true;
        break;
      }
      if (impacted) break;
    }
    weapon.speed = std::max(0.0F, weapon.speed - 0.1F);
  }
  std::erase_if(weapons, [](const auto& weapon) { return weapon.kind == WeaponKind::None; });
  weapons.insert(weapons.end(), drops.begin(), drops.end());
}

}
