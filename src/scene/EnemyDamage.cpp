#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "Results.hpp"
#include <algorithm>

// The blows of the player, and how an enemy falls, dies and loses his weapon.
namespace oh {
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

// scrGetAmmo: a stolen gun is not quite full.
constexpr i32 stolenAmmo(WeaponKind weapon) {
  return weapon == WeaponKind::Rifle ? 20 : weapon == WeaponKind::Pistol ? 12 : magazine(weapon);
}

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

i32 bruteFrame(const EnemyState& brute, std::mt19937& random) {
  const auto variant = randomInt(random, 0, 1);
  // The source takes a picture that does not exist for an inspector who was shot standing, and shows a torn body.
  if (brute.police) return brute.blasted ? variant : 2;
  return variant + (brute.blasted ? 0 : 2);
}

bool bleed(EnemyState& brute, RoomState& state, MissionScore& score) {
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
  const i32 exposure = exposureFactor(state);
  score.record(chief ? CombatAward::ChiefShot : CombatAward::BruteShot, brute.position, exposure, brute.hits);
  if (chief) dropEnemyWeapon(brute, state.weapons, state.random, 0, 0);
  else flashBackground(state.effects, 12 + exposure * 4, false);
  if (brute.speed > 0 && brute.police) dropHat(state.effects, true, brute.position, brute.direction, brute.speed * 0.5F);
  if (brute.speed > 0) killEnemy(brute, EnemySprite::BruteDead, bruteFrame(brute, state.random), brute.direction, brute.speed);
  else killEnemy(brute, EnemySprite::BruteDying, 1, brute.direction, 0);
  return false;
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

WeaponDrop spawnWeaponDrop(WeaponKind kind, glm::vec2 position, f32 direction, f32 speed,
                           i32 ammo, std::mt19937& random) {
  return {kind, position, direction, speed, randomBetween(random, 0, 360),
          randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F, randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F, ammo};
}

PlayerInventory seizeEnemy(EnemyState& enemy, RoomState& state, bool steal) {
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

WeaponKind playerMelee(const Room& room, glm::vec2 player, f32 direction, PlayerInventory inventory,
                 RoomState& state, MissionScore& score, bool lethalFists) {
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
      if (armedVictim) flashBackground(state.effects, 12 + exposure * 4, false);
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

void finishEnemy(EnemyState& enemy, PlayerInventory inventory, RoomState& state, MissionScore& score) {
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

}
