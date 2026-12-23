#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "Results.hpp"
#include <glm/geometric.hpp>
#include <algorithm>

// What every bullet hits on its way.
namespace oh {
namespace {

// Everybody who can see the victim of a shot through a thin wall knows where the player is.
void alarmWitnesses(const Room& room, RoomState& state, glm::vec2 victim, glm::vec2 player) {
  const EnemyEnvironment world{room, room.geometry(state), state.doors};
  for (auto& enemy : state.enemies) {
    const bool dog = enemy.kind == EnemyKind::Dog;
    if (!combatTarget(enemy) || isIdle(enemy) || enemy.kind == EnemyKind::Chief || (enemy.weapon == WeaponKind::None && !dog && enemy.kind != EnemyKind::Brute) || !lineClear(world, enemy.position, victim)) continue;
    if (dog) {
      alarmDog(world, enemy, player);
      continue;
    }
    stopPath(enemy);
    enemy.alertDelay = -1;
    enemy.attackReload = 10;
    if (isGun(enemy.weapon)) enemy.mode = EnemyMode::Aim;
    else if (!startPath(world, enemy, player, EnemyMode::Navigate)) startSearch(enemy);
  }
}

// A shot at him can be a feat and flashes the background. objPolice, objWaiter, objChief and the guests of the hotel have
// neither.
bool givesFeats(const EnemyState& enemy) {
  if (enemy.kind == EnemyKind::Dog || enemy.kind == EnemyKind::Brute) return true;
  return !enemy.police && !isWaiter(enemy) && !isGuest(enemy.kind) && enemy.kind != EnemyKind::Chief;
}

}

std::optional<BulletHit> stepBullets(const Room& room, std::optional<glm::vec2> player, RoomState& state, MissionScore& missionScore, bool exposed) {
  auto& random = state.random;
  const i32 exposure = exposureFactor(state);
  std::optional<BulletHit> playerHit;
  // The collision lines of GMX use the same spacing, so a pellet cannot skip a wall or a door.
  constexpr i32 parts = 4;
  for (auto& bullet : state.bullets) bullet.previous = bullet.position;
  for (i32 part = 0; part < parts && !state.bullets.empty(); ++part) {
    struct Hits {
      i32 pellets = 0;
      f32 direction = 0;
      bool farShot = false;
      bool throughWall = false;
      bool police = false;
    };
    std::vector<Hits> hits(state.enemies.size());
    std::erase_if(state.bullets, [&](Bullet& bullet) {
      const auto along = directionVector(bullet.direction);
      bullet.position += along * bullet.speed / static_cast<f32>(parts);
      const auto shape = collisionShape(room.enemyAssets.bulletMask, bullet.position, bullet.direction);
      breakGlass(room, state, shape, along);
      if (!bullet.hostile) burstAquarium(room, state, shape);
      if (bullet.hostile && exposed && player && overlaps(shape, collisionShape(room.playerMask, *player, 0, glm::vec2(playerHit ? 1.5F : 1.0F)))) {
        playerHit = BulletHit{playerHit ? playerHit->bullets + 1 : 1, bullet.direction};
        addBloodCloud(state.effects, *player, bullet.direction - 170, 1, bullet.direction - 170, 0.9F);
        return true;
      }
      for (usize index = 0; index < state.enemies.size(); ++index) {
        const auto& enemy = state.enemies[index];
        // Bullets fly over an ambusher who kneels.
        const bool rises = enemy.kind == EnemyKind::Ambusher && lockTarget(enemy) && enemy.frame <= 4;
        const bool hotel = (isWaiter(enemy) || isGuest(enemy.kind)) && enemy.active && !enemy.corpse;
        if (bullet.hostile || !(combatTarget(enemy) || rises || hotel)) continue;
        const auto body = collisionShape(room.enemyAssets.art(enemy.sprite()).mask, enemy.position, enemy.direction, glm::vec2(1.5F));
        if (!overlaps(shape, body)) continue;
        hits[index] = {hits[index].pellets + 1, bullet.direction, glm::distance(bullet.position, bullet.origin) > 150, bullet.entry.has_value(), bullet.police};
        addBloodCloud(state.effects, enemy.position, bullet.direction - 170, 1, bullet.direction - 170, 0.9F);
        return true;
      }
      if (!bullet.hostile && std::ranges::any_of(state.scenes, [&](auto& scene) { return scene->stopBullet(bullet, shape, room, state); })) return true;
      for (usize index = 0; index < state.doors.size(); ++index) {
        auto& door = state.doors[index];
        if (!overlaps(shape, door.shape(room.doors[index]))) continue;
        hitWall(state.effects, bullet.position + along * 14.0F, bullet.direction);
        door.push(room.doors[index], bullet.direction, bullet.speed * 0.2F);
        return true;
      }
      const bool inside = std::ranges::any_of(room.thinWalls, [&](const auto& wall) { return overlaps(shape, wall); });
      if (inside && !bullet.inWall) {
        hitWall(state.effects, bullet.position + along * 14.0F, bullet.direction);
        bullet.entry = bullet.position - along * 16.0F;
      }
      bullet.inWall = inside;
      if (!stopsBullet(room, state, shape)) return false;
      hitWall(state.effects, bullet.position + along * 14.0F, bullet.direction);
      return true;
    });
    for (usize index = 0; index < hits.size(); ++index) {
      const auto [pellets, direction, farShot, throughWall, police] = hits[index];
      auto& enemy = state.enemies[index];
      if (pellets == 0) continue;
      // The source has a mark for the bullets of the police, so the player gets no points for them, but never sets it.
      MissionScore unused;
      auto& score = police ? unused : missionScore;
      const bool dog = enemy.kind == EnemyKind::Dog;
      if (throughWall && !dog && player) alarmWitnesses(room, state, enemy.position, *player);
      const bool feat = givesFeats(enemy);
      // objDogPatrol and objInspector have no Sneaky Shot.
      const bool sneaky = throughWall && feat && !dog && !enemy.police;
      const bool sharp = farShot && feat;
      if (sneaky) score.record(CombatAward::WallShot, enemy.position);
      if (sharp) score.record(CombatAward::LongShot, enemy.position);
      // The hit is enough, also if he survives it. It brings no points, so the color of a combo stays.
      if (sneaky || sharp) flashBackground(state.effects, 12, state.effects.comboFlash);
      if (enemy.kind == EnemyKind::Brute || enemy.kind == EnemyKind::Chief) {
        enemy.hits += pellets;
        enemy.blasted |= pellets > 3;
        enemy.speed = std::max(0.0F, enemy.speed - 0.2F);
        spillBlood(state.effects, enemy.position, direction, {.sprays = 2 * pellets, .drops = 1 + pellets / 2, .clouds = pellets});
        state.sounds.push_back(Sound::Hit);
        continue;
      }
      // One enemy in two has the energy for a single bullet, and even then every other bullet is enough. A man who idles has none.
      if (pellets == 1 && !enemy.wounded && !isIdle(enemy) && !state.sureShots && randomInt(random, 0, 3) == 0) {
        enemy.wounded = true;
        spillBlood(state.effects, enemy.position, direction, {.sprays = 2, .drops = 1, .clouds = 1});
        continue;
      }
      if (dog) {
        score.record(CombatAward::DogShot, enemy.position, exposure, pellets);
        spillBlood(state.effects, enemy.position, direction, {.sprays = 2 * pellets, .drops = 1 + pellets / 2, .clouds = pellets});
        flashBackground(state.effects, 12 + exposure * 4, false);
        state.sounds.push_back(Sound::Hit);
        killEnemy(enemy, EnemySprite::DogShot, pellets > 1 ? 3 : randomInt(random, 1, 2), direction,
                  randomBetween(random, 1.5F, 2.5F) + static_cast<f32>(pellets) * 0.15F);
        continue;
      }
      if (isGuest(enemy.kind)) {
        score.record(CombatAward::PlainShot, enemy.position, exposure, pellets);
        const bool sits = enemy.kind != EnemyKind::ToiletGuest;
        spillBlood(state.effects, enemy.position, direction, {.sprays = (sits ? 6 : 2) * pellets, .drops = (sits ? 6 : 1) + pellets / 2, .clouds = pellets + (sits ? 4 : 0)});
        state.sounds.push_back(Sound::Hit);
        const auto body = enemy.kind == EnemyKind::EatingGuest ? EnemySprite::EatingDead : sits ? EnemySprite::CallingDead : EnemySprite::ToiletDead;
        killEnemy(enemy, body, 0, 0, 0);
        continue;
      }
      const bool armedVictim = armed(enemy);
      const auto dropDirection = direction + randomBetween(random, -70, -30);
      const auto award = !feat ? (armedVictim ? CombatAward::PlainShot : CombatAward::UnarmedPoliceShot) :
                         enemy.kind == EnemyKind::Ambusher ? CombatAward::AmbusherShot :
                         armedVictim ? CombatAward::GunKillArmedEnemy : CombatAward::GunKillUnarmedEnemy;
      score.record(award, enemy.position, exposure, pellets);
      dropEnemyWeapon(enemy, state.weapons, random, dropDirection, randomBetween(random, 2, 4));
      spillBlood(state.effects, enemy.position, direction, {.sprays = 2 * pellets, .drops = 1 + pellets / 2, .clouds = pellets});
      if (feat) flashBackground(state.effects, 12 + exposure * 4, false);
      state.sounds.push_back(Sound::Hit);
      if (isWaiter(enemy)) {
        killEnemy(enemy, pellets > 1 ? EnemySprite::WaiterShotgun : EnemySprite::WaiterRifle, randomInt(random, 0, 2), direction,
                  randomBetween(random, 1.5F, 2.5F) + static_cast<f32>(pellets) * 0.15F);
        continue;
      }
      const bool front = randomInt(random, 0, 2) == 2;
      const auto sprite = pellets > 1 ? (front ? EnemySprite::FrontShotgun : EnemySprite::BackShotgun)
                                      : (front ? EnemySprite::FrontRifle : EnemySprite::BackRifle);
      const auto frame = randomInt(random, 0, 3);
      const auto speed = 1.5F + randomBetween(random, 0, 1) + static_cast<f32>(pellets) * 0.15F;
      const auto rare = enemy.police ? sprite : rareDeath(sprite, random);
      if (enemy.police) dropHat(state.effects, false, enemy.position, direction);
      // A hit in the head throws him down where he stands.
      const bool headshot = rare == EnemySprite::BackHeadshot;
      spillGore(state.effects, headshot ? rare : sprite, frame, enemy.position, direction);
      killEnemy(enemy, rare, rare == sprite ? frame : 0, headshot ? direction - 180 : direction, headshot ? 0 : speed);
    }
  }
  return playerHit;
}

}
