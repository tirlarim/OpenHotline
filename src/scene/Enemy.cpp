#include "Enemy.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "Results.hpp"
#include "WalkRoom.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace oh {
namespace {

bool isIdle(const EnemyState& enemy) {
  return enemy.kind == EnemyKind::Pee || enemy.kind == EnemyKind::Smoke || enemy.kind == EnemyKind::Sitting ||
         enemy.kind == EnemyKind::Doorman || enemy.kind == EnemyKind::Drinking || enemy.kind == EnemyKind::Phoning;
}

bool isWaiter(const EnemyState& enemy) {
  return enemy.kind == EnemyKind::Waiter;
}

bool armed(const EnemyState& enemy) {
  return isIdle(enemy) || enemy.kind == EnemyKind::Brute || enemy.weapon != WeaponKind::None;
}

// scrPoliceGetWeapon knows only the weapons of the station.
bool takes(const EnemyState& enemy, WeaponKind weapon) {
  if (enemy.police) return weapon == WeaponKind::Rifle || weapon == WeaponKind::Shotgun || weapon == WeaponKind::NightStick;
  return enemiesUse(weapon);
}

WeaponKind randomPoliceGun(std::mt19937& random) {
  return randomInt(random, 0, 1) == 0 ? WeaponKind::Rifle : WeaponKind::Shotgun;
}

WeaponKind randomGun(std::mt19937& random) {
  constexpr std::array guns{WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::DoubleBarrel};
  return guns[static_cast<usize>(randomInt(random, 0, 2))];
}

// scrGetAmmo: a stolen gun is not quite full.
constexpr i32 stolenAmmo(WeaponKind weapon) {
  return weapon == WeaponKind::Rifle ? 20 : weapon == WeaponKind::Pistol ? 12 : magazine(weapon);
}

void stopCombat(EnemyState& enemy) {
  enemy.light = 0;
  enemy.recoil = 0;
  enemy.mode = EnemyMode::Idle;
  enemy.alertDelay = -1;
  enemy.attacking = false;
  enemy.path.clear();
  enemy.waypoint = 0;
}

void stunEnemy(EnemyState& enemy, f32 direction, f32 speed, std::mt19937& random) {
  stopCombat(enemy);
  // objKnockedOut records where the enemy fell. It stands up there if its resting place is obstructed.
  enemy.spawn = enemy.position;
  enemy.knockedOut = true;
  enemy.direction = direction;
  enemy.speed = speed;
  enemy.frame = 1;
  enemy.recovery = randomBetween(random, 100, 220);
}

void knockOut(EnemyState& enemy, const DoorDefinition& door, const DoorState& state,
              std::vector<WeaponDrop>& weapons, std::mt19937& random) {
  // In the Metro, a slammed idle enemy drops a bat (horizontal door) or knife (vertical door).
  const f32 base = door.horizontal ? ((state.swingSpeed > 0) != door.mirrored ? 90.0F : 270.0F)
                                    : ((state.swingSpeed > 0) != door.mirrored ? 0.0F : 180.0F);
  const auto dropDirection = base + randomBetween(random, -15, 15) + 25;
  const auto dropSpeed = randomBetween(random, 1, 3);
  dropEnemyWeapon(enemy, weapons, random, dropDirection, dropSpeed,
                  door.horizontal ? WeaponKind::Bat : WeaponKind::Knife);
  stunEnemy(enemy, base + randomBetween(random, -15, 15), std::abs(state.swingSpeed) * 0.5F, random);
}

// The standing mask is larger than the knocked-out mask, so a body that came to rest at a wall may not fit.
void placeRecoveredEnemy(const EnemyEnvironment& world, EnemyState& enemy) {
  const auto fits = [&](glm::vec2 position) { return freePosition(world, enemyShape(world.room, enemy, position)); };
  const auto resting = enemy.position;
  if (fits(resting)) return;
  if (enemy.kind != EnemyKind::Hobo && fits(enemy.spawn)) {
    enemy.position = enemy.spawn;
    return;
  }
  // objHobo calls move_outside_solid with a limit of 16 pixels. The recovered enemy faces back along its slide,
  // so try that direction first at each distance and fan out from it.
  for (i32 pixel = 1; pixel <= 16; ++pixel) {
    for (const f32 turn : {0.0F, 45.0F, -45.0F, 90.0F, -90.0F, 135.0F, -135.0F, 180.0F}) {
      const auto position = resting + static_cast<f32>(pixel) * directionVector(enemy.direction + turn);
      if (!fits(position)) continue;
      enemy.position = position;
      return;
    }
  }
  enemy.position = enemy.spawn;
}

void stepKnockedOut(const EnemyEnvironment& world, EnemyState& enemy) {
  const auto& room = world.room;
  if (enemy.speed > 0) {
    if (moveEnemy(world, enemy, enemy.speed * directionVector(enemy.direction))) {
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
  if (enemy.frame < static_cast<f32>(room.enemyAssets.art(enemy.sprite()).frames.size())) return;
  enemy.knockedOut = false;
  if (enemy.kind == EnemyKind::Hobo) {
    enemy.attackReload = 13;
  } else {
    enemy.kind = EnemyKind::Unarmed;
  }
  enemy.mode = EnemyMode::Idle;
  enemy.direction -= 180;
  enemy.frame = 0;
  enemy.checkDelay = 0;
  placeRecoveredEnemy(world, enemy);
  enemy.spawn = enemy.position;
}

enum class Arms : u8 { Any, Gun, Melee };

// An idle enemy has noticed the player. He has a gun or a melee weapon now.
void takeArms(EnemyState& enemy, std::mt19937& random, Arms arms = Arms::Any) {
  if (arms == Arms::Gun || (arms == Arms::Any && randomInt(random, 0, 1) == 0)) {
    enemy.kind = EnemyKind::Gunman;
    enemy.weapon = randomGun(random);
    enemy.ammo = magazine(enemy.weapon);
    enemy.attackReload = 13;
  } else {
    enemy.kind = EnemyKind::Stationary;
    enemy.weapon = static_cast<WeaponKind>(randomInt(random, 2, 5));
    enemy.ammo = 0;
  }
  enemy.frame = 0;
  enemy.mode = EnemyMode::Charge;
  enemy.checkDelay = 15;
}

// objEnemySitDrink takes a sip every four seconds.
void sip(const WalkRoom& room, EnemyState& enemy) {
  constexpr i32 interval = 250;
  constexpr f32 speed = 0.2F;
  if (enemy.smokeDelay > 0) {
    --enemy.smokeDelay;
    return;
  }
  const auto length = static_cast<f32>(room.enemyAssets.art(EnemySprite::Drinking).frames.size());
  enemy.frame += speed;
  if (enemy.frame < length) return;
  enemy.frame = 0;
  enemy.smokeDelay = interval - static_cast<i32>(length / speed);
}

// objEnemySit and objEnemySitDrink get up for a player in sight. They have a gun or a melee weapon then.
void stepSitting(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, std::mt19937& random) {
  if (enemy.mode != EnemyMode::Rise) {
    if (enemy.kind == EnemyKind::Drinking) sip(world.room, enemy);
    if (enemy.checkDelay > 0) {
      --enemy.checkDelay;
      return;
    }
    enemy.checkDelay = 30;
    if (!player || glm::distance(enemy.position, *player) >= 220 || !clearSight(world, enemy, *player, 3)) return;
    enemy.mode = EnemyMode::Rise;
    enemy.frame = 1;
    return;
  }
  enemy.frame += 0.5F;
  if (enemy.frame < static_cast<f32>(world.room.enemyAssets.art(EnemySprite::Rise).frames.size())) return;
  // Everybody in the hotel has a gun. The man at the entrance of the mafia club and the one at the bar of the bowling alley never do.
  takeArms(enemy, random, world.room.id == RoomId::HotelEntrance ? Arms::Gun : world.room.id == RoomId::MafiaClubEntrance || world.room.id == RoomId::BowlingAlley ? Arms::Melee : Arms::Any);
  enemy.position += 16.0F * directionVector(enemy.direction);
  placeRecoveredEnemy(world, enemy);
  enemy.spawn = enemy.position;
}

void stepIdle(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player,
              std::mt19937& random) {
  const auto& room = world.room;
  if (enemy.kind == EnemyKind::Pee || enemy.kind == EnemyKind::Phoning) {
    animate(room, enemy, 0.15F);
  } else if (enemy.smokeDelay > 0) {
    --enemy.smokeDelay;
  } else {
    enemy.frame += 0.2F;
    if (enemy.frame >= static_cast<f32>(room.enemyAssets.art(EnemySprite::Smoke).frames.size())) {
      enemy.frame = 0;
      enemy.smokeDelay = randomInt(random, 100, 299);
    }
  }
  if (enemy.checkDelay > 0) {
    --enemy.checkDelay;
    return;
  }
  enemy.checkDelay = enemy.kind == EnemyKind::Pee ? 20 : 15;
  if (player && glm::distance(enemy.position, *player) < 220 && clearSight(world, enemy, *player, 3)) {
    if (enemy.weapon != WeaponKind::None) {
      // The man with the phone always draws a gun, and the one at the toilet of the mafia club never does.
      const bool toilet = enemy.kind == EnemyKind::Pee && room.id == RoomId::MafiaClubFloor3;
      takeArms(enemy, random, enemy.kind == EnemyKind::Phoning ? Arms::Gun : toilet ? Arms::Melee : Arms::Any);
      // The man at the toilet stands in it, and from there he would see only porcelain.
      leaveWall(world, enemy);
      return;
    }
    // In the Metro both idle objects replace themselves with an alerted objEnemyMeleeStationary.
    enemy.kind = EnemyKind::Stationary;
    enemy.weapon = WeaponKind::Club;
    enemy.ammo = 24;
    enemy.mode = EnemyMode::Charge;
    enemy.frame = randomBetween(random, 0, 1000);
    enemy.checkDelay = 15;
  }
}

void startAttack(EnemyState& enemy) {
  enemy.attacking = true;
  enemy.frame = 1;
  enemy.attackReload = 30;
}

void advanceAttack(const WalkRoom& room, EnemyState& enemy) {
  enemy.frame += enemy.kind == EnemyKind::Brute && !enemy.police ? 0.5F : enemy.speed > 0 ? enemy.speed * 0.1F : 1.0F;
  if (enemy.frame >= static_cast<f32>(room.enemyAssets.art(enemy.sprite()).frames.size())) {
    enemy.attacking = false;
    enemy.frame = 0;
    if (enemy.kind != EnemyKind::Brute || !enemy.police) enemy.scaleY = -enemy.scaleY;
  }
}

void charge(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player) {
  const auto delta = player - enemy.position;
  const auto distance = glm::length(delta);
  if (distance > 12) {
    // scrHoboStep passes a higher speed cap to scrAttack than the Metro guards.
    const f32 speedCap = enemy.kind == EnemyKind::Hobo ? 4.0F : 3.0F;
    auto velocity = enemy.speed * directionVector(enemy.direction) + delta / distance * 0.5F;
    const auto length = glm::length(velocity);
    if (length > speedCap) velocity *= speedCap / length;
    enemy.speed = std::min(speedCap, length);
    if (length > 0) enemy.direction = directionOf(velocity);
  } else {
    enemy.speed = std::max(0.0F, enemy.speed - 0.25F);
    if (distance > 0) enemy.direction = turnToward(enemy.direction, directionOf(delta), 10);
  }
  // The enclosing object Step and the melee script both decrement reload.
  if (enemy.attackReload > 0) --enemy.attackReload;
  else if (distance < (enemy.kind == EnemyKind::Brute ? 24 : 18)) startAttack(enemy);
  if (enemy.speed > 0 && !moveEnemy(world, enemy, enemy.speed * directionVector(enemy.direction))) enemy.speed = 0;
}

void stepMelee(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player) {
  const auto& room = world.room;
  if (enemy.mode == EnemyMode::Patrol || enemy.mode == EnemyMode::Charge) leaveWall(world, enemy);
  if (enemy.attackReload > 0) --enemy.attackReload;
  if (enemy.checkDelay > 0) --enemy.checkDelay;

  if (!player && enemy.attacking) {
    enemy.speed = 0;
    advanceAttack(room, enemy);
    if (!enemy.attacking) resumePost(world, enemy);
    return;
  }
  if (!player && enemy.alerted()) resumePost(world, enemy);
  if (enemy.mode == EnemyMode::Standby && enemy.checkDelay == 0 &&
      glm::distance(enemy.position, enemy.spawn) > 4) {
    resumePost(world, enemy);
    if (enemy.mode == EnemyMode::Standby) enemy.checkDelay = 20;
  }
  if (player && !enemy.alerted() && enemy.checkDelay == 0) {
    enemy.checkDelay = 30;
    const auto distance = glm::distance(enemy.position, *player);
    if (distance < world.sight || enemy.speed > 0) {
      const auto sight = look(world, enemy, *player);
      if (sight == Sight::Clear && enemy.alertDelay < 0) enemy.alertDelay = 15;
      if (sight == Sight::ThroughFurniture) {
        if (!startPath(world, enemy, *player, EnemyMode::Navigate)) startSearch(enemy);
      }
    }
  }
  if (player && enemy.alertDelay > 0 && --enemy.alertDelay == 0) startCharge(enemy);

  if (enemy.mode == EnemyMode::Charge && player) {
    if (look(world, enemy, *player) != Sight::Clear) {
      if (!startPath(world, enemy, *player, EnemyMode::Navigate)) startSearch(enemy);
    } else {
      charge(world, enemy, *player);
    }
  }
  if (enemy.mode == EnemyMode::Navigate && player) navigate(world, enemy, *player);

  if (enemy.mode == EnemyMode::Return) {
    if (followPath(world, enemy) != PathProgress::Moving) {
      stopPath(enemy);
      enemy.mode = EnemyMode::Standby;
      enemy.speed = 0;
      enemy.direction = enemy.startDirection;
    }
  }
  if (enemy.mode == EnemyMode::Patrol) patrol(world, enemy);
  if (enemy.mode == EnemyMode::Standby) enemy.speed = 0;

  if (enemy.attacking) {
    advanceAttack(room, enemy);
  } else if (enemy.mode == EnemyMode::Search) {
    enemy.frame += enemy.kind == EnemyKind::Mobile ? 0.2F : 0.15F;
    if (enemy.frame >= static_cast<f32>(room.enemyAssets.art(enemy.sprite()).frames.size())) resumePost(world, enemy);
  } else if (enemy.speed > 0) {
    animate(room, enemy, enemy.speed * 0.1F);
  }
}

}

i32 bruteFrame(const EnemyState& brute, std::mt19937& random) {
  const auto variant = randomInt(random, 0, 1);
  // The source takes a picture that does not exist for an inspector who was shot standing, and shows a torn body.
  if (brute.police) return brute.blasted ? variant : 2;
  return variant + (brute.blasted ? 0 : 2);
}

bool bleed(EnemyState& brute, WalkRoomState& state, MissionScore& score) {
  constexpr i32 mostHits = 6;
  if (brute.hits == 0) return true;
  if (brute.numbness > 0) {
    --brute.numbness;
    return false;
  }
  brute.numbness = std::max(0, 4 - brute.hits);
  brute.blood -= 1 + static_cast<f32>(brute.hits) * 0.25F;
  if (chance(state.effects, 4)) sprinkleBlood(state.effects, brute.position, 16);
  if (brute.blood > 0 && brute.hits <= mostHits) return true;
  const bool chief = brute.kind == EnemyKind::Chief;
  score.record(chief ? CombatAward::ChiefShot : CombatAward::BruteShot, brute.position, exposureFactor(state), brute.hits);
  if (chief) dropEnemyWeapon(brute, state.weapons, state.random, 0, 0);
  if (brute.speed > 0 && brute.police) dropHat(state.effects, true, brute.position, brute.direction, brute.speed * 0.5F);
  if (brute.speed > 0) killEnemy(brute, EnemySprite::BruteDead, bruteFrame(brute, state.random), brute.direction, brute.speed);
  else killEnemy(brute, EnemySprite::BruteDying, 1, brute.direction, 0);
  return false;
}

namespace {

// scrGoGetWeapon looks past furniture but not through a window, because nobody gets through its frame.
bool behindWindow(const WalkRoom& room, const EnemyState& enemy, glm::vec2 target) {
  const auto delta = target - enemy.position;
  const auto samples = static_cast<i32>(std::ceil(glm::length(delta) / 4));
  for (i32 index = 1; index <= samples; ++index) {
    const auto shape = enemyShape(room, enemy, enemy.position + delta * (static_cast<f32>(index) / static_cast<f32>(samples)));
    if (std::ranges::any_of(room.glass, [&](const GlassPanel& panel) { return overlaps(shape, panel.bounds); })) return true;
  }
  return false;
}

// Where he can stand and pick this up. Nothing for a weapon in a pool or behind a sofa.
std::optional<glm::vec2> standBeside(const EnemyEnvironment& world, const EnemyState& enemy, glm::vec2 weapon) {
  const auto fits = [&](glm::vec2 place) { return freePosition(world, enemyShape(world.room, enemy, place)); };
  if (fits(weapon)) return weapon;
  constexpr f32 reach = 6;
  std::optional<glm::vec2> best;
  for (f32 angle = 0; angle < 360; angle += 30) {
    const auto place = weapon + reach * directionVector(angle);
    if (fits(place) && (!best || glm::distance(place, enemy.position) < glm::distance(*best, enemy.position))) best = place;
  }
  return best;
}

void stepUnarmed(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player,
                 WalkRoomState& state) {
  constexpr f32 grasp = 8;
  auto& weapons = state.weapons;
  const auto& room = world.room;
  const bool hobo = enemy.kind == EnemyKind::Hobo;
  // On his way to a weapon he may brush against the furniture.
  if (!hobo && enemy.mode != EnemyMode::SeekWeapon) leaveWall(world, enemy);
  const auto wants = [&](const WeaponDrop& weapon) { return weapon.speed <= 0 && takes(enemy, weapon.kind) && (!hobo || weapon.kind == WeaponKind::Bat); };
  const auto within = [&](glm::vec2 place) {
    return std::ranges::find_if(weapons, [&](const WeaponDrop& weapon) { return wants(weapon) && glm::distance(weapon.position, place) < grasp; });
  };
  const bool seeks = enemy.mode == EnemyMode::SeekWeapon && !enemy.path.empty() && within(enemy.pathGoal) != weapons.end();
  if (enemy.checkDelay > 0) --enemy.checkDelay;
  if (!seeks) {
    stopPath(enemy);
    if (enemy.mode == EnemyMode::SeekWeapon) enemy.mode = EnemyMode::Idle;
  }
  if (!seeks && enemy.checkDelay == 0) {
    std::vector<glm::vec2> found;
    for (const auto& weapon : weapons) {
      if (!wants(weapon) || (!hobo && glm::distance(enemy.position, weapon.position) >= 220)) continue;
      if (clearSight(world, enemy, weapon.position, 4) && !behindWindow(room, enemy, weapon.position)) found.push_back(weapon.position);
    }
    std::ranges::sort(found, {}, [&](glm::vec2 place) { return glm::distance(enemy.position, place); });
    for (const auto weapon : found) {
      const auto place = standBeside(world, enemy, weapon);
      if (!place || !startPath(world, enemy, *place, EnemyMode::SeekWeapon)) continue;
      // The grid ends a little before the wall that the weapon lies at.
      if (enemy.path.back() != *place) enemy.path.push_back(*place);
      break;
    }
    if (enemy.path.empty()) {
      enemy.mode = EnemyMode::Idle;
      constexpr i32 rest = 10;
      enemy.checkDelay = rest;
    }
  }
  if (enemy.mode == EnemyMode::SeekWeapon) {
    if (followPath(world, enemy) != PathProgress::Moving) stopPath(enemy);
    animate(room, enemy, 0.2F);
    if (const auto nearest = within(enemy.position); nearest != weapons.end()) {
      stopPath(enemy);
      enemy.weapon = nearest->kind;
      enemy.ammo = nearest->ammo;
      enemy.usedWeapon = nearest->used;
      if (hobo) {
        enemy.mode = EnemyMode::Standby;
        enemy.speed = 0;
        enemy.frame = 0;
      } else {
        enemy.kind = isGun(enemy.weapon) ? EnemyKind::Gunman : EnemyKind::Mobile;
        enemy.mode = EnemyMode::Patrol;
        if (isGun(enemy.weapon)) enemy.attackReload = 13;
      }
      weapons.erase(nearest);
      state.sounds.push_back(Sound::PickUp);
    }
  } else if (player && glm::distance(enemy.position, *player) < 64) {
    enemy.mode = EnemyMode::Flee;
    enemy.direction = directionOf(*player - enemy.position);
    const auto before = enemy.position;
    moveEnemy(world, enemy, -directionVector(enemy.direction));
    // He stands still in a corner and does not walk on the spot.
    enemy.speed = glm::distance(before, enemy.position) > 0.1F ? 1.0F : 0.0F;
    if (enemy.speed > 0) animate(room, enemy, 0.1F);
  } else {
    enemy.mode = EnemyMode::Idle;
    enemy.speed = 0;
  }
}

bool lineClear(const EnemyEnvironment& world, glm::vec2 from, glm::vec2 to) {
  const auto& room = world.room;
  const auto& doors = world.doors;
  const auto delta = to - from;
  const i32 steps = std::max(1, static_cast<i32>(std::ceil(glm::length(delta) / 4)));
  for (i32 index = 0; index <= steps; ++index) {
    const f32 progress = static_cast<f32>(index) / static_cast<f32>(steps);
    const auto shape = collisionShape(room.enemyAssets.weaponMask, from + delta * progress);
    if (!clearOfWalls(world, shape)) return false;
    for (usize door = 0; door < doors.size(); ++door) {
      if (overlaps(shape, doors[door].shape(room.doors[door]))) return false;
    }
  }
  return true;
}

void stepWeapons(const EnemyEnvironment& world, WalkRoomState& state, MissionScore& score) {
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
        // scrEnemyDieMelee chooses one of four weapons for an idle man, and scrEnemyHit always a knife.
        const auto idleWeapon = state.deadlyThrows ? static_cast<WeaponKind>(randomInt(random, 2, 5)) : WeaponKind::Knife;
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

void dropEnemyWeapon(EnemyState& enemy, std::vector<WeaponDrop>& weapons, std::mt19937& random,
                     f32 direction, f32 speed, WeaponKind idleWeapon) {
  if (enemy.kind == EnemyKind::Chief) {
    // Each hand lets go of a gun.
    for (const f32 side : {-1.0F, 1.0F}) {
      weapons.push_back(spawnWeaponDrop(enemy.weapon, enemy.position + 8.0F * directionVector(enemy.direction + side * 90),
                                        enemy.direction + side * randomBetween(random, 80, 100), randomBetween(random, 0, 3), enemy.ammo, random));
    }
    enemy.weapon = WeaponKind::None;
    enemy.ammo = 0;
    return;
  }
  if (isIdle(enemy) && enemy.weapon == WeaponKind::None) {
    enemy.weapon = idleWeapon;
    enemy.ammo = isGun(idleWeapon) ? magazine(idleWeapon) : idleWeapon == WeaponKind::Bat ? 0 : 24;
  }
  if (enemy.weapon != WeaponKind::None) {
    weapons.push_back(spawnWeaponDrop(enemy.weapon, enemy.position, direction, speed, enemy.ammo, random));
    weapons.back().used = enemy.usedWeapon;
  }
  enemy.weapon = WeaponKind::None;
  enemy.ammo = 0;
}

namespace {

// The same death in another uniform. The police have fewer pictures than the gang, so every other blow leaves the same body.
EnemySprite uniformed(const EnemyState& enemy, EnemySprite sprite) {
  if (enemy.kind == EnemyKind::Chief) return sprite == EnemySprite::BruteDying ? EnemySprite::ChiefDying : EnemySprite::ChiefDead;
  if (!enemy.police) return sprite;
  switch (sprite) {
    case EnemySprite::FrontBlunt: return EnemySprite::PoliceFrontBlunt;
    case EnemySprite::BackShotgun: return EnemySprite::PoliceBackShotgun;
    case EnemySprite::FrontShotgun: return EnemySprite::PoliceFrontShotgun;
    case EnemySprite::BackRifle: return EnemySprite::PoliceBackRifle;
    case EnemySprite::FrontRifle: return EnemySprite::PoliceFrontRifle;
    case EnemySprite::BluntKill: return EnemySprite::PoliceBluntKill;
    case EnemySprite::BackBashed: return EnemySprite::PoliceBashed;
    case EnemySprite::BackDrilled: return EnemySprite::PoliceDrilled;
    case EnemySprite::BruteDying: return EnemySprite::InspectorDying;
    case EnemySprite::BruteDead: return EnemySprite::InspectorDead;
    default: return EnemySprite::PoliceBackBlunt;
  }
}

}

void killEnemy(EnemyState& enemy, EnemySprite sprite, i32 frame, f32 direction, f32 speed) {
  stopCombat(enemy);
  enemy.knockedOut = false;
  enemy.executing = false;
  enemy.corpse = uniformed(enemy, sprite);
  enemy.frame = static_cast<f32>(frame);
  enemy.direction = direction;
  enemy.speed = speed;
  enemy.recovery = 0;
  enemy.scaleY = 1;
}

bool combatTarget(const EnemyState& enemy) {
  return enemy.active && !enemy.corpse && !enemy.knockedOut &&
         enemy.kind != EnemyKind::Briefcase && enemy.kind != EnemyKind::Hobo && enemy.kind != EnemyKind::Ambusher &&
         !isWaiter(enemy) && !isGuest(enemy.kind);
}

bool lockTarget(const EnemyState& enemy) {
  return combatTarget(enemy) || ((enemy.kind == EnemyKind::Ambusher || isWaiter(enemy)) && enemy.active && !enemy.corpse);
}

i32 exposureFactor(const WalkRoomState& state) {
  // scrGetFactor counts alert objEnemy instances, including an armed victim until it is replaced.
  return static_cast<i32>(std::ranges::count_if(state.enemies, [](const EnemyState& enemy) {
    return combatTarget(enemy) && armed(enemy) && enemy.alerted();
  }));
}

namespace {

EnemySprite policeSprite(const EnemyState& enemy) {
  const bool searches = enemy.mode == EnemyMode::Search;
  if (enemy.knockedOut) return EnemySprite::PoliceDown;
  if (enemy.kind == EnemyKind::Brute) {
    return enemy.attacking ? EnemySprite::InspectorAttack : searches ? EnemySprite::InspectorSearch : EnemySprite::Inspector;
  }
  if (enemy.weapon == WeaponKind::Rifle) return searches ? EnemySprite::PoliceSearchRifle : EnemySprite::PoliceRifle;
  if (enemy.weapon == WeaponKind::Shotgun) return searches ? EnemySprite::PoliceSearchShotgun : EnemySprite::PoliceShotgun;
  if (enemy.weapon != WeaponKind::NightStick) return EnemySprite::PoliceUnarmed;
  return enemy.attacking ? EnemySprite::PoliceAttack : searches ? EnemySprite::PoliceSearchStick : EnemySprite::PoliceStick;
}

}

EnemySprite EnemyState::sprite() const {
  if (corpse) return *corpse;
  if (police) return policeSprite(*this);
  if (kind == EnemyKind::Chief) return mode == EnemyMode::Idle ? EnemySprite::ChiefTalk : mode == EnemyMode::Rise ? EnemySprite::ChiefArm : EnemySprite::ChiefShoot;
  if (kind == EnemyKind::Hobo) {
    if (knockedOut) return EnemySprite::HoboKnockedOut;
    if (attacking) return EnemySprite::HoboAttack;
    return weapon == WeaponKind::Bat ? EnemySprite::HoboBat : EnemySprite::HoboUnarmed;
  }
  if (kind == EnemyKind::Officer) return knockedOut ? EnemySprite::OfficerDown : EnemySprite::Officer;
  if (knockedOut) return EnemySprite::KnockedOut;
  if (kind == EnemyKind::Ambusher) return frame > 0 ? EnemySprite::Kneel : EnemySprite::KneelAim;
  if (kind == EnemyKind::Dog) return mode == EnemyMode::Eat ? EnemySprite::DogEat : EnemySprite::Dog;
  if (kind == EnemyKind::Pee) return EnemySprite::Pee;
  if (kind == EnemyKind::Smoke) return EnemySprite::Smoke;
  if (kind == EnemyKind::Briefcase) return EnemySprite::Briefcase;
  if (kind == EnemyKind::Brute) return attacking ? EnemySprite::BruteAttack : mode == EnemyMode::Search ? EnemySprite::BruteSearch : EnemySprite::Brute;
  if (kind == EnemyKind::Doorman) return EnemySprite::Doorman;
  if (kind == EnemyKind::Waiter) return mode == EnemyMode::Aim ? EnemySprite::WaiterGun : tray ? EnemySprite::WaiterTray : EnemySprite::WaiterBottle;
  const bool surrenders = mode == EnemyMode::Surrender;
  if (kind == EnemyKind::EatingGuest) return surrenders ? EnemySprite::EatingSurrender : EnemySprite::EatingGuest;
  if (kind == EnemyKind::CallingGuest) return surrenders ? EnemySprite::CallingSurrender : EnemySprite::CallingGuest;
  if (kind == EnemyKind::ToiletGuest) return surrenders ? EnemySprite::ToiletSurrender : EnemySprite::ToiletGuest;
  if (surrenders) return EnemySprite::GiveUp;
  if (kind == EnemyKind::Sitting) return mode == EnemyMode::Rise ? EnemySprite::Rise : EnemySprite::Sit;
  if (kind == EnemyKind::Drinking) return mode == EnemyMode::Rise ? EnemySprite::Rise : EnemySprite::Drinking;
  if (kind == EnemyKind::Phoning) return EnemySprite::Phoning;
  switch (weapon) {
    case WeaponKind::Club: return attacking ? EnemySprite::AttackClub :
        mode == EnemyMode::Search ? EnemySprite::SearchClub : EnemySprite::Club;
    case WeaponKind::Pipe: return attacking ? EnemySprite::AttackPipe :
        mode == EnemyMode::Search ? EnemySprite::SearchPipe : EnemySprite::Pipe;
    case WeaponKind::Bat: return attacking ? EnemySprite::AttackBat :
        mode == EnemyMode::Search ? EnemySprite::SearchBat : EnemySprite::Bat;
    case WeaponKind::Knife: return attacking ? EnemySprite::AttackKnife :
        mode == EnemyMode::Search ? EnemySprite::SearchKnife : EnemySprite::Knife;
    case WeaponKind::Rifle: return mode == EnemyMode::Search ? EnemySprite::SearchRifle : EnemySprite::Rifle;
    case WeaponKind::Shotgun: return mode == EnemyMode::Search ? EnemySprite::SearchShotgun : EnemySprite::Shotgun;
    case WeaponKind::DoubleBarrel: return mode == EnemyMode::Search ? EnemySprite::SearchDoubleBarrel : EnemySprite::DoubleBarrel;
    case WeaponKind::Pistol: return mode == EnemyMode::Search ? EnemySprite::SearchPistol : EnemySprite::Pistol;
    case WeaponKind::Uzi:
    case WeaponKind::SubmachineGun:
    case WeaponKind::Cue:
    case WeaponKind::BrokenCue:
    case WeaponKind::Axe:
    case WeaponKind::NightStick:
    case WeaponKind::Crowbar:
    case WeaponKind::Drill:
    case WeaponKind::Pan:
    case WeaponKind::BoilingPot:
    case WeaponKind::Pot:
    case WeaponKind::SilencedUzi:
    case WeaponKind::Trophy:
    case WeaponKind::ThrowingKnife:
    case WeaponKind::None: return EnemySprite::Unarmed;
  }
  return EnemySprite::Unarmed;
}

WeaponDrop spawnWeaponDrop(WeaponKind kind, glm::vec2 position, f32 direction, f32 speed,
                           i32 ammo, std::mt19937& random) {
  return {kind, position, direction, speed, randomBetween(random, 0, 360),
          randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F, randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F, ammo};
}

bool combatLineClear(const WalkRoom& room, const WalkRoomState& state, glm::vec2 from, glm::vec2 to) {
  return lineClear({room, room.geometry(state), state.doors}, from, to);
}

WeaponKind playerMelee(const WalkRoom& room, glm::vec2 player, f32 direction, PlayerInventory inventory,
                 WalkRoomState& state, MissionScore& score, bool lethalFists) {
  const EnemyEnvironment world{room, room.geometry(state), state.doors};
  auto& random = state.random;
  const auto weapon = inventory.weapon;
  const auto offset = directionVector(direction) * 12.0F;
  const auto probe = collisionShape(room.playerMask, player + offset * 2.0F);
  for (auto& enemy : state.enemies) {
    if (enemy.kind == EnemyKind::Hobo) {
      if (!enemy.active || enemy.corpse || enemy.knockedOut ||
          !(inventory.unarmed() || weapon == WeaponKind::Bat)) continue;
      const auto strike = collisionShape(room.playerMask, player + directionVector(direction) * 16.0F);
      if (!overlaps(strike, enemyShape(room, enemy, enemy.position)) ||
          !lineClear(world, enemy.position, player)) continue;
      dropEnemyWeapon(enemy, state.weapons, random, randomBetween(random, 0, 360), randomBetween(random, 0, 2));
      state.sounds.push_back(Sound::DoorHit);
      if (weapon == WeaponKind::Bat) {
        spillBlood(state.effects, enemy.position, directionOf(enemy.position - player));
        state.sounds.push_back(Sound::Hit);
      }
      stunEnemy(enemy, directionOf(enemy.position - player), 2, random);
      continue;
    }
    if (enemy.kind == EnemyKind::Briefcase) {
      // objESubwayStatic has its own standing hit probe and death sprite.
      if (!enemy.active || enemy.corpse || inventory.briefcase) continue;
      const auto reach = weapon == WeaponKind::None ? 12.0F : 16.0F;
      const auto strike = collisionShape(room.playerMask, player + directionVector(direction) * reach);
      if (!overlaps(strike, enemyShape(room, enemy, enemy.position)) ||
          !lineClear(world, enemy.position, player)) continue;
      if (!state.briefcase) {
        // objESubwayStatic drops the case six pixels to its side. objBriefcase keeps the default direction of zero.
        state.briefcase = BriefcaseDrop{
            enemy.position + directionVector(enemy.direction - 90) * 6.0F,
            randomBetween(random, 1, 2), randomBetween(random, 0, 360),
            randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F, randomBetween(random, 0, 360)};
      }
      const auto frame = randomInt(random, 0, 1) + (weapon == WeaponKind::Knife ? 2 : 0);
      score.record(CombatAward::CarrierKill, enemy.position);
      state.sounds.insert(state.sounds.end(), {Sound::DoorHit, Sound::Hit});
      if (weapon == WeaponKind::Knife) state.sounds.push_back(Sound::Cut);
      spillBlood(state.effects, enemy.position, directionOf(enemy.position - player));
      killEnemy(enemy, EnemySprite::SubwayDead, frame, directionOf(enemy.position - player), 2);
      continue;
    }
    if (enemy.kind == EnemyKind::ToiletGuest && weapon == WeaponKind::Axe && enemy.active && !enemy.corpse) {
      const auto strike = collisionShape(room.playerMask, player + offset);
      const auto body = enemyShape(room, enemy, enemy.position);
      if ((!overlaps(strike, body) && !overlaps(probe, body)) || !lineClear(world, enemy.position, player)) continue;
      // The source forgets to count him.
      score.record(CombatAward::MeleeKillUnarmedEnemy, enemy.position, exposureFactor(state));
      behead(state.effects, enemy.position);
      state.sounds.insert(state.sounds.end(), {Sound::Hit, Sound::Cut});
      killEnemy(enemy, EnemySprite::ToiletBeheaded, 0, 0, 0);
      continue;
    }
    if (!combatTarget(enemy) || enemy.kind == EnemyKind::Brute) continue;
    if (!overlaps(probe, enemyShape(room, enemy, enemy.position)) &&
        !overlaps(probe, enemyShape(room, enemy, enemy.position + offset))) continue;
    if (!lineClear(world, enemy.position, player)) continue;

    const bool dog = enemy.kind == EnemyKind::Dog;
    // The drill only knocks somebody out, like a fist.
    const bool lethal = (weapon != WeaponKind::None && weapon != WeaponKind::Drill) || (lethalFists && inventory.unarmed());
    const bool chief = enemy.kind == EnemyKind::Chief;
    if ((dog || chief || enemy.mode == EnemyMode::Surrender) && !lethal) continue;
    const bool armedVictim = armed(enemy) || dog;
    const i32 exposure = exposureFactor(state);
    const auto impactDirection = directionOf(enemy.position - player);
    const auto dropDirection = enemy.direction + randomBetween(random, -70, -30);
    dropEnemyWeapon(enemy, state.weapons, random, dropDirection, randomBetween(random, 2, 4));
    if (!lethal) {
      if (armedVictim) score.record(CombatAward::PunchKnockout, enemy.position, exposure);
      stunEnemy(enemy, impactDirection + randomBetween(random, -10, 10), 3, random);
      shakeCamera(state.effects, 3);
      state.sounds.push_back(Sound::DoorHit);
    } else {
      score.record(armedVictim ? CombatAward::MeleeKillArmedEnemy : CombatAward::MeleeKillUnarmedEnemy,
                   enemy.position, exposure);
      if (armedVictim && exposure > 1) flashBackground(state.effects, 12 + exposure * 4, false);
      spillBlood(state.effects, enemy.position, impactDirection);
      shakeCamera(state.effects, 7);
      if (enemy.police) dropHat(state.effects, false, enemy.position, impactDirection);
      if (dog) {
        const bool cut = weapon == WeaponKind::Knife || weapon == WeaponKind::BrokenCue || weapon == WeaponKind::Axe;
        if (cut) state.sounds.push_back(Sound::Cut);
        else state.sounds.insert(state.sounds.end(), {Sound::Hit, Sound::Punch});
        killEnemy(enemy, cut ? EnemySprite::DogCut : EnemySprite::DogBlunt, randomInt(random, 0, 2) + (cut ? 4 : 3), impactDirection,
                  randomBetween(random, 1.5F, 2.5F));
        continue;
      }
      if (weapon == WeaponKind::BrokenCue) {
        // The splinter stays in the body.
        state.sounds.push_back(Sound::Cut);
        killEnemy(enemy, randomInt(random, 0, 2) == 2 ? EnemySprite::FrontImpaled : EnemySprite::BackImpaled, randomInt(random, 0, 1),
                  impactDirection, randomBetween(random, 1.5F, 2.5F));
        return WeaponKind::None;
      }
      if (weapon == WeaponKind::Axe) {
        const auto frame = randomInt(random, 0, 3);
        state.sounds.insert(state.sounds.end(), {Sound::Cut, Sound::Hit});
        spillGore(state.effects, EnemySprite::BackSlashed, frame, enemy.position, impactDirection);
        if (cutOff(state.effects, frame, enemy.position, impactDirection)) {
          auto& piece = state.effects.stains.back();
          piece.position = piece.previous = pieceStart(world, enemy.position, piece.position);
        }
        killEnemy(enemy, EnemySprite::BackSlashed, frame, impactDirection, randomBetween(random, 1.5F, 2.5F));
        continue;
      }
      const bool knife = weapon == WeaponKind::Knife;
      if (knife) state.sounds.push_back(Sound::Cut);
      else state.sounds.insert(state.sounds.end(), {Sound::Hit, Sound::Punch});
      if (chief) {
        // The source leaves the body of a gangster here.
        killEnemy(enemy, EnemySprite::ChiefDead, 0, impactDirection, randomBetween(random, 1.5F, 2.5F));
        continue;
      }
      auto sprite = knife ? EnemySprite::BackCut :
          (randomInt(random, 0, 2) == 2 ? EnemySprite::FrontBlunt : EnemySprite::BackBlunt);
      const auto frame = knife ? randomInt(random, 2, 4) : enemy.police ? randomInt(random, 0, 12) : randomInt(random, 4, 14);
      const auto speed = randomBetween(random, 1.5F, 2.5F);
      const auto rare = enemy.police ? sprite : rareDeath(sprite, random);
      // The head is open in other pictures of the police.
      const bool open = sprite == EnemySprite::BackBlunt ? frame == 2 || frame == 6 : frame >= 2 && frame <= 4;
      spillGore(state.effects, sprite, !enemy.police || knife ? frame : open ? 6 : 0, enemy.position, impactDirection);
      killEnemy(enemy, rare, rare == sprite ? frame : 0, impactDirection, rare == EnemySprite::Crawl ? 0 : speed);
      // Nobody crawls out of a wall.
      if (rare == EnemySprite::Crawl && !freePosition(world, enemyShape(room, enemy, enemy.position))) {
        killEnemy(enemy, sprite, frame, impactDirection, speed);
      }
      if (weapon == WeaponKind::Cue) return WeaponKind::BrokenCue;
    }
  }
  return weapon;
}

void hearShot(const WalkRoom& room, glm::vec2 player, WalkRoomState& state) {
  const f32 range = state.quietShots ? 100 : 300;
  constexpr usize listeners = 3;
  const EnemyEnvironment world{room, room.geometry(state), state.doors};
  // A shot in the hotel calls everybody who waits there.
  for (auto& enemy : state.enemies) {
    if (!inHotel(room.id) || !combatTarget(enemy)) continue;
    if (enemy.kind == EnemyKind::Doorman) drawGun(enemy);
    if (enemy.kind != EnemyKind::Sitting || enemy.mode == EnemyMode::Rise) continue;
    enemy.mode = EnemyMode::Rise;
    enemy.frame = 1;
  }
  struct Listener {
    EnemyState* enemy;
    glm::vec2 goal;
    f32 length;
  };
  std::vector<Listener> heard;
  for (auto& enemy : state.enemies) {
    const bool deaf = enemy.weapon == WeaponKind::None && enemy.kind != EnemyKind::Dog && enemy.kind != EnemyKind::Brute;
    // A sentry keeps his place whatever he hears, but not at the police station.
    if (!combatTarget(enemy) || isIdle(enemy) || (enemy.kind == EnemyKind::Sentry && !enemy.police) || enemy.kind == EnemyKind::Chief || deaf || enemy.alerted() ||
        glm::distance(enemy.position, player) > range) continue;
    // scrHearPlayer sends everyone to another place near the player, with no wall between.
    auto goal = player;
    for (i32 attempt = 0; attempt < 20; ++attempt) {
      const auto place = player + glm::vec2(randomBetween(state.random, -64, 64), randomBetween(state.random, -64, 64));
      if (!lineClear(world, player, place)) continue;
      goal = place;
      break;
    }
    const auto path = world.geometry.navigation.path(enemy.position, goal);
    if (path.empty()) continue;
    f32 length = 0;
    auto from = enemy.position;
    for (const auto point : path) {
      length += glm::distance(from, point);
      from = point;
    }
    heard.push_back({&enemy, goal, length});
  }
  std::ranges::stable_sort(heard, {}, &Listener::length);
  if (heard.size() > listeners) heard.resize(listeners);
  for (const auto& [enemy, goal, length] : heard) {
    if (enemy->kind == EnemyKind::Dog) {
      alarmDog(world, *enemy, player);
      continue;
    }
    enemy->alertDelay = -1;
    startPath(world, *enemy, goal, EnemyMode::Navigate);
  }
}

// Everybody who can see the victim of a shot through a thin wall knows where the player is.
void alarmWitnesses(const WalkRoom& room, WalkRoomState& state, glm::vec2 victim, glm::vec2 player) {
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

std::optional<BulletHit> stepBullets(const WalkRoom& room, std::optional<glm::vec2> player, WalkRoomState& state, MissionScore& missionScore) {
  auto& random = state.random;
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
      if (bullet.hostile && player && overlaps(shape, collisionShape(room.playerMask, *player, 0, glm::vec2(playerHit ? 1.5F : 1.0F)))) {
        playerHit = BulletHit{playerHit ? playerHit->bullets + 1 : 1, bullet.direction};
        addBloodCloud(state.effects, *player, bullet.direction - 170, 1, bullet.direction - 170, 0.9F);
        return true;
      }
      if (auto& producer = state.producer; producer && producer->standing() && !bullet.hostile &&
          overlaps(shape, collisionShape(room.producer->mask, producer->position))) {
        ++producer->bullets;
        producer->push += along;
        hitWall(state.effects, bullet.position, bullet.direction);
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
      if (!bullet.hostile && hitPrisoner(room, state, shape, bullet.direction)) return true;
      if (!bullet.hostile && hitOfficer(room, state, shape, bullet)) return true;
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
      if (throughWall && !dog) {
        score.record(CombatAward::WallShot, enemy.position);
        if (player) alarmWitnesses(room, state, enemy.position, *player);
      }
      if (farShot) score.record(CombatAward::LongShot, enemy.position);
      if (enemy.kind == EnemyKind::Brute || enemy.kind == EnemyKind::Chief) {
        enemy.hits += pellets;
        enemy.blasted |= pellets > 3;
        enemy.speed = std::max(0.0F, enemy.speed - 0.2F);
        spillBlood(state.effects, enemy.position, direction, {.sprays = 2 * pellets, .drops = 1 + pellets / 2, .clouds = pellets});
        state.sounds.push_back(Sound::Hit);
        continue;
      }
      // One enemy in two has the energy for a single bullet, and even then every other bullet is enough.
      if (pellets == 1 && !enemy.wounded && !state.sureShots && randomInt(random, 0, 3) == 0) {
        enemy.wounded = true;
        spillBlood(state.effects, enemy.position, direction, {.sprays = 2, .drops = 1, .clouds = 1});
        continue;
      }
      if (dog) {
        score.record(CombatAward::DogShot, enemy.position, exposureFactor(state), pellets);
        spillBlood(state.effects, enemy.position, direction, {.sprays = 2 * pellets, .drops = 1 + pellets / 2, .clouds = pellets});
        flashBackground(state.effects, 12, false);
        state.sounds.push_back(Sound::Hit);
        killEnemy(enemy, EnemySprite::DogShot, pellets > 1 ? 3 : randomInt(random, 1, 2), direction,
                  randomBetween(random, 1.5F, 2.5F) + static_cast<f32>(pellets) * 0.15F);
        continue;
      }
      if (isGuest(enemy.kind)) {
        score.record(CombatAward::GuestShot, enemy.position, exposureFactor(state), pellets);
        const bool sits = enemy.kind != EnemyKind::ToiletGuest;
        spillBlood(state.effects, enemy.position, direction, {.sprays = (sits ? 6 : 2) * pellets, .drops = (sits ? 6 : 1) + pellets / 2, .clouds = pellets + (sits ? 4 : 0)});
        state.sounds.push_back(Sound::Hit);
        const auto body = enemy.kind == EnemyKind::EatingGuest ? EnemySprite::EatingDead : sits ? EnemySprite::CallingDead : EnemySprite::ToiletDead;
        killEnemy(enemy, body, 0, 0, 0);
        continue;
      }
      const bool armedVictim = armed(enemy);
      const auto dropDirection = direction + randomBetween(random, -70, -30);
      const auto award = enemy.kind == EnemyKind::Ambusher || isWaiter(enemy) ? CombatAward::AmbusherShot :
                         armedVictim ? CombatAward::GunKillArmedEnemy : CombatAward::GunKillUnarmedEnemy;
      score.record(award, enemy.position, exposureFactor(state), pellets);
      dropEnemyWeapon(enemy, state.weapons, random, dropDirection, randomBetween(random, 2, 4));
      spillBlood(state.effects, enemy.position, direction, {.sprays = 2 * pellets, .drops = 1 + pellets / 2, .clouds = pellets});
      flashBackground(state.effects, 12, false);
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

PlayerInventory seizeEnemy(EnemyState& enemy, WalkRoomState& state, bool steal) {
  auto& random = state.random;
  PlayerInventory loot;
  // scrThroatEnemy finds any weapon on an idle man. Only his other deaths leave one of two guns.
  const bool idle = isIdle(enemy);
  if (idle) enemy.weapon = WeaponKind::None;
  if (steal) {
    loot.weapon = idle ? static_cast<WeaponKind>(randomInt(random, 0, 6)) : enemy.weapon;
    loot.ammo = stolenAmmo(loot.weapon);
    enemy.weapon = WeaponKind::None;
    enemy.ammo = 0;
  } else {
    const auto direction = enemy.direction + randomBetween(random, -115, -65);
    const auto speed = randomBetween(random, 2, 3);
    dropEnemyWeapon(enemy, state.weapons, random, direction, speed, static_cast<WeaponKind>(randomInt(random, 0, 6)));
  }
  stopCombat(enemy);
  enemy.knockedOut = true;
  return loot;
}

void finishEnemy(EnemyState& enemy, PlayerInventory inventory, WalkRoomState& state, MissionScore& score) {
  const bool punch = inventory.unarmed();
  const auto award = punch ? CombatAward::PunchExecution :
                     enemy.kind == EnemyKind::Hobo ? CombatAward::HoboBatExecution :
                     inventory.weapon == WeaponKind::BrokenCue ? CombatAward::SplinterExecution :
                     inventory.weapon == WeaponKind::Drill ? CombatAward::DrillExecution : CombatAward::WeaponExecution;
  score.record(award, enemy.position, exposureFactor(state));
  if (enemy.kind == EnemyKind::Hobo) {
    state.sounds.push_back(Sound::MissionClear);
    killEnemy(enemy, punch ? EnemySprite::HoboBashed : EnemySprite::HoboGround, punch ? 0 : 3, enemy.direction, 0);
    return;
  }
  const auto weapon = inventory.weapon;
  const auto sprite = punch ? EnemySprite::BackBashed :
                      weapon == WeaponKind::BoilingPot ? EnemySprite::DeadScalded :
                      weapon == WeaponKind::Cue ? EnemySprite::DeadPierced :
                      weapon == WeaponKind::Axe ? EnemySprite::Hewn :
                      weapon == WeaponKind::BrokenCue ? EnemySprite::GroundImpaled :
                      weapon == WeaponKind::Drill ? EnemySprite::BackDrilled :
                      weapon == WeaponKind::Knife ? EnemySprite::FrontSlit : EnemySprite::BluntKill;
  const i32 frame = punch ? randomInt(state.random, 0, 3) :
                    weapon == WeaponKind::BoilingPot || weapon == WeaponKind::Drill ? 0 :
                    weapon == WeaponKind::Cue || weapon == WeaponKind::Axe ? 3 : weapon == WeaponKind::BrokenCue ? 15 :
                    weapon == WeaponKind::Knife ? randomInt(state.random, 0, 1) : 11;
  killEnemy(enemy, sprite, frame, enemy.direction, 0);
}

EnemyState spawnEnemy(const EnemySpawn& spawn, std::mt19937& random) {
  EnemyState enemy{spawn.kind, spawn.position, spawn.position};
  enemy.police = spawn.police;
  if (spawn.direction) enemy.direction = *spawn.direction;
  else if (spawn.kind == EnemyKind::Briefcase || spawn.kind == EnemyKind::Hobo) {
    enemy.direction = randomBetween(random, 260, 280);
  }
  else if (spawn.kind == EnemyKind::Smoke || spawn.kind == EnemyKind::Stationary || spawn.kind == EnemyKind::Phoning) {
    enemy.direction = randomBetween(random, 0, 360);
  }
  enemy.startDirection = enemy.direction;
  if (spawn.kind == EnemyKind::Mobile) {
    enemy.weapon = spawn.police ? WeaponKind::NightStick : static_cast<WeaponKind>(randomInt(random, 2, 5));
    enemy.ammo = spawn.police ? 0 : 24;
    enemy.speed = 1;
    enemy.mode = EnemyMode::Patrol;
  } else if (spawn.kind == EnemyKind::Stationary) {
    // The Room Start event of objEnemyMeleeStationary chooses a melee weapon and clears ammo.
    enemy.weapon = spawn.police ? WeaponKind::NightStick : static_cast<WeaponKind>(randomInt(random, 2, 5));
    enemy.ammo = 0;
    enemy.mode = EnemyMode::Standby;
  } else if (spawn.kind == EnemyKind::Hobo) {
    enemy.weapon = WeaponKind::Bat;
    enemy.mode = EnemyMode::Standby;
    enemy.attackReload = 13;
  }
  else if (spawn.kind == EnemyKind::Gunman) {
    enemy.weapon = !spawn.police ? randomGun(random) : spawn.weapon == WeaponKind::Shotgun ? spawn.weapon : randomPoliceGun(random);
    enemy.ammo = magazine(enemy.weapon);
    enemy.direction = randomBetween(random, 0, 360);
    enemy.speed = static_cast<f32>(randomInt(random, 0, 1));
    enemy.turnDelay = randomInt(random, 60, 119);
    enemy.attackReload = 13;
    enemy.mode = EnemyMode::Patrol;
  } else if (spawn.kind == EnemyKind::Guard) {
    enemy.weapon = spawn.weapon;
    enemy.ammo = magazine(enemy.weapon);
    enemy.speed = 1;
    enemy.attackReload = 13;
    enemy.mode = EnemyMode::Patrol;
  } else if (spawn.kind == EnemyKind::Sentry) {
    enemy.weapon = spawn.police ? randomPoliceGun(random) : spawn.weapon;
    enemy.ammo = magazine(enemy.weapon);
    if (!spawn.direction) enemy.direction = randomBetween(random, 0, 360);
    enemy.attackReload = 13;
    enemy.mode = EnemyMode::Patrol;
  } else if (spawn.kind == EnemyKind::Sitting || spawn.kind == EnemyKind::Doorman || spawn.kind == EnemyKind::Drinking || spawn.kind == EnemyKind::Phoning) {
    // Whoever is killed in his seat leaves one of two guns.
    enemy.weapon = randomInt(random, 0, 1) == 0 ? WeaponKind::Shotgun : WeaponKind::Rifle;
    enemy.ammo = magazine(enemy.weapon);
    enemy.frame = spawn.kind == EnemyKind::Sitting || spawn.kind == EnemyKind::Drinking ? static_cast<f32>(randomInt(random, 0, 2)) : 0;
    if (spawn.kind == EnemyKind::Drinking) enemy.smokeDelay = randomInt(random, 0, 249);
  } else if (spawn.kind == EnemyKind::Waiter) {
    enemy.weapon = WeaponKind::Uzi;
    enemy.ammo = magazine(enemy.weapon);
    enemy.tray = spawn.tray;
    enemy.direction = randomBetween(random, 0, 360);
    enemy.speed = static_cast<f32>(randomInt(random, 0, 1));
    enemy.turnDelay = randomInt(random, 100, 399);
    enemy.wounded = true;
  } else if (isGuest(spawn.kind)) {
    enemy.wounded = true;
  }
  else if (spawn.kind == EnemyKind::Ambusher) {
    enemy.weapon = WeaponKind::Rifle;
    // What is left for the player. He himself never runs out.
    enemy.ammo = 20;
    enemy.frame = 5;
    enemy.attackReload = 20;
    enemy.mode = EnemyMode::Aim;
    // The first bullet kills him.
    enemy.wounded = true;
  }
  else if (spawn.kind == EnemyKind::Chief) {
    enemy.weapon = WeaponKind::SubmachineGun;
    // What is left for the player in each of the two guns. He himself never runs out.
    enemy.ammo = 10;
  }
  else if (spawn.kind == EnemyKind::Brute) {
    enemy.speed = 1;
    enemy.mode = EnemyMode::Patrol;
    enemy.attackReload = 15;
  }
  else if (spawn.kind == EnemyKind::Dog) {
    enemy.speed = 1;
    enemy.mode = EnemyMode::Patrol;
    enemy.frame = randomBetween(random, 0, 8);
  }
  if (spawn.kind == EnemyKind::Pee || spawn.kind == EnemyKind::Mobile ||
      spawn.kind == EnemyKind::Stationary) enemy.frame = randomBetween(random, 0, 1000);
  enemy.checkDelay = randomInt(random, 0, isIdle(enemy) ? 9 : 29);
  // Outside of the Metro, whoever is killed while he idles leaves one of two guns.
  if ((spawn.kind == EnemyKind::Pee || spawn.kind == EnemyKind::Smoke) && spawn.weapon != WeaponKind::None) {
    enemy.weapon = randomInt(random, 0, 1) == 0 ? WeaponKind::Shotgun : WeaponKind::Rifle;
    enemy.ammo = magazine(enemy.weapon);
  }
  if (spawn.kind == EnemyKind::Smoke) enemy.smokeDelay = randomInt(random, 10, 109);
  return enemy;
}

namespace {

// Nobody leaves the house any more when the player is in it. Whoever is still outside then may come in.
std::span<const CollisionBox> exitsFor(const WalkRoom& room, const WalkRoomState& state, const EnemyState& enemy) {
  constexpr f32 near = 48;
  const auto& exits = state.shutExits;
  if (!std::ranges::any_of(exits, [&](const CollisionBox& exit) { return glm::distance(exit.center(), enemy.position) < near; })) return {};
  const auto shape = enemyShape(room, enemy, enemy.position);
  const bool passes = std::ranges::any_of(exits, [&](const CollisionBox& exit) { return overlaps(shape, exit); });
  if (passes || (room.street && room.street->contains(enemy.position))) return {};
  return exits;
}

}

std::optional<EnemyHit> stepEnemies(const WalkRoom& room, std::optional<glm::vec2> player,
                                  WalkRoomState& state, MissionScore& score, bool lethal) {
  const EnemyEnvironment house{room, room.geometry(state), state.doors};
  std::optional<EnemyHit> hit;
  stepWeapons(house, state, score);
  for (auto& enemy : state.enemies) {
    if (!enemy.active || enemy.executing) continue;
    const EnemyEnvironment world{room, house.geometry, state.doors, true, exitsFor(room, state, enemy), state.hardToSpot ? 100.0F : 220.0F};
    if (enemy.corpse) {
      if (enemy.speed > 0) {
        if (moveEnemy(world, enemy, enemy.speed * directionVector(enemy.direction))) {
          enemy.speed = std::max(0.0F, enemy.speed - 0.1F);
        } else {
          enemy.speed = 0;
        }
      }
      if (!stepDying(world, enemy, state) && enemy.speed == 0 && !enemy.bled) {
        enemy.bled = true;
        bleedCorpse(state.effects, *enemy.corpse, static_cast<i32>(enemy.frame), enemy.position, enemy.direction, enemy.scaleY);
      }
      continue;
    }
    if (enemy.knockedOut) {
      stepKnockedOut(world, enemy);
      continue;
    }
    // objESubwayStatic has its own encounter and does not inherit objEnemy.
    if (enemy.kind == EnemyKind::Briefcase) continue;
    if (enemy.kind == EnemyKind::Ambusher) {
      stepAmbusher(world, enemy, player, state);
      continue;
    }
    if (isWaiter(enemy)) {
      stepWaiter(world, enemy, player, state);
      continue;
    }
    if (isGuest(enemy.kind)) {
      stepGuest(world, enemy, player);
      continue;
    }
    if (enemy.kind == EnemyKind::Chief) {
      stepChief(world, enemy, player, state, score);
      continue;
    }
    const bool brute = enemy.kind == EnemyKind::Brute;
    if (brute && !bleed(enemy, state, score)) continue;
    const bool hobo = enemy.kind == EnemyKind::Hobo;
    const bool attacked = enemy.attacking;
    const bool dog = enemy.kind == EnemyKind::Dog;
    if (dog) {
      if (stepDog(world, enemy, player, state)) {
        if (!hit) hit = EnemyHit{.weapon = WeaponKind::None, .attacker = enemy.position, .dog = static_cast<usize>(&enemy - state.enemies.data())};
        if (lethal) player.reset();
      }
    } else if (enemy.mode == EnemyMode::Surrender) enemy.frame = std::min(5.0F, enemy.frame + 0.15F);
    else if (enemy.kind == EnemyKind::Sitting || enemy.kind == EnemyKind::Drinking) stepSitting(world, enemy, player, state.random);
    else if (enemy.kind == EnemyKind::Doorman) stepDoorman(world, enemy, player);
    else if (isIdle(enemy)) {
      const auto frame = enemy.frame;
      const bool phones = enemy.kind == EnemyKind::Phoning;
      stepIdle(world, enemy, player, state.random);
      if (enemy.kind == EnemyKind::Smoke && enemy.frame < frame) exhaleSmoke(state.effects, enemy.position, enemy.direction);
      if (phones && enemy.kind != EnemyKind::Phoning) dropPhone(state.effects, enemy.position);
    }
    else if (enemy.kind == EnemyKind::Unarmed || (hobo && enemy.weapon == WeaponKind::None)) {
      stepUnarmed(world, enemy, player, state);
    } else if (isGun(enemy.weapon)) stepGunman(world, enemy, player, state);
    else stepMelee(world, enemy, player);
    if (!attacked && enemy.attacking) state.sounds.push_back(Sound::Swing);

    if (hobo) {
      // objHobo only hits with its forward probe while the attack plays at full speed.
      const auto ahead = enemy.position + 8.0F * directionVector(enemy.direction);
      if (player && enemy.attacking && enemy.speed == 0 &&
          overlaps(enemyShape(room, enemy, ahead), collisionShape(room.playerMask, *player)) &&
          lineClear(world, enemy.position, *player)) {
        if (!hit) hit = EnemyHit{enemy.weapon, enemy.position};
        if (lethal) player.reset();
      }
      continue;
    }

    if (brute && player && enemy.attacking &&
        overlaps(enemyShape(room, enemy, enemy.position + 16.0F * directionVector(enemy.direction)), collisionShape(room.playerMask, *player)) &&
        lineClear(world, enemy.position, *player)) {
      if (!hit) hit = EnemyHit{WeaponKind::None, enemy.position};
      if (lethal && enemy.police) {
        // An inspector has an electric shocker.
        addSparks(state.effects, enemy.position + 16.0F * directionVector(enemy.direction - 35 * enemy.scaleY));
        state.sounds.push_back(Sound::Electric);
      }
      if (lethal) player.reset();
    }

    const auto shape = enemyShape(room, enemy, enemy.position);
    for (usize index = 0; index < state.doors.size(); ++index) {
      auto& door = state.doors[index];
      const bool quiet = std::abs(door.swingSpeed) < DoorState::quietSpeed;
      const auto contact = door.contactEnemy(room.doors[index], enemy.position, shape, dog || brute);
      if (contact == DoorState::EnemyContact::Opened && quiet) state.sounds.push_back(Sound::DoorOpen);
      if (contact == DoorState::EnemyContact::KnockedOut) {
        score.record(armed(enemy) ? CombatAward::DoorSlam : CombatAward::UnarmedDoorSlam,
                     room.doors[index].draw.position, exposureFactor(state));
        // objDoorH gives a bat to everybody who idles behind a door at the entrance of the club, as in the Metro, and in the washroom of the mafia.
        if ((room.id == RoomId::ClubEntrance || room.id == RoomId::MafiaClubFloor3) && room.doors[index].horizontal && isIdle(enemy)) enemy.weapon = WeaponKind::None;
        knockOut(enemy, room.doors[index], state.doors[index], state.weapons, state.random);
        if (state.lethalDoors) {
          const auto sprite = randomInt(state.random, 0, 2) == 2 ? EnemySprite::FrontBlunt : EnemySprite::BackBlunt;
          if (enemy.police) dropHat(state.effects, false, enemy.position, enemy.direction);
          killEnemy(enemy, sprite, randomInt(state.random, 4, 14), enemy.direction, enemy.speed);
        }
        shakeCamera(state.effects, 6);
        flashBackground(state.effects, 12, false);
        state.sounds.push_back(Sound::DoorHit);
        break;
      }
    }
    if (player && !enemy.knockedOut && enemy.mode == EnemyMode::Charge && enemy.weapon != WeaponKind::None && !isGun(enemy.weapon)) {
      // objEnemyMelee and objEnemyMeleeStationary check their body mask at the current
      // position and eight pixels ahead after the melee step. A confirmed contact kills.
      const auto playerShape = collisionShape(room.playerMask, *player);
      const auto ahead = enemy.position + 8.0F * directionVector(enemy.direction);
      if (overlaps(enemyShape(room, enemy, enemy.position), playerShape) ||
          overlaps(enemyShape(room, enemy, ahead), playerShape)) {
        if (!enemy.attacking) {
          startAttack(enemy);
          state.sounds.push_back(Sound::Swing);
        }
        enemy.speed = 0;
        if (!hit) hit = EnemyHit{enemy.weapon, enemy.position};
        if (lethal) player.reset();
      }
    }
  }
  return hit;
}

}
