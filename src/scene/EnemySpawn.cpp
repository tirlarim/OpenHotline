#include "EnemyRules.hpp"
#include "Gunfire.hpp"

// How every kind of enemy begins.
namespace oh {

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

}
