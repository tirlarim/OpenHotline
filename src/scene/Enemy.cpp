#include "Enemy.hpp"
#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "Results.hpp"
#include "Room.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>

namespace oh {
namespace {

// scrPoliceGetWeapon knows only the weapons of the station.
bool takes(const EnemyState& enemy, WeaponKind weapon) {
  if (enemy.police) return weapon == WeaponKind::Rifle || weapon == WeaponKind::Shotgun || weapon == WeaponKind::NightStick;
  return enemiesUse(weapon);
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
  if (freePosition(world, enemyShape(world.room, enemy, enemy.position))) return;
  if (enemy.kind != EnemyKind::Hobo && freePosition(world, enemyShape(world.room, enemy, enemy.spawn))) {
    enemy.position = enemy.spawn;
    return;
  }
  // objHobo calls move_outside_solid with a limit of 16 pixels. The recovered enemy faces back along its slide.
  if (!leaveWall(world, enemy, enemy.direction, 16)) enemy.position = enemy.spawn;
}

// One step of a body that slides over the floor. A locked door is a wall to it. The source lets it pass through every other
// door, so a man who is hit next to one lands behind it. Here it pushes the door away and waits until the door has swung
// out of its way. A door that it already lies under does not hold it.
bool slideBody(const EnemyEnvironment& world, EnemyState& enemy, std::vector<DoorState>& doors) {
  constexpr f32 push = 8;
  const auto& room = world.room;
  const auto delta = enemy.speed * directionVector(enemy.direction);
  const auto here = enemyShape(room, enemy, enemy.position);
  const auto there = enemyShape(room, enemy, enemy.position + delta);
  for (usize index = 0; index < doors.size(); ++index) {
    const auto& door = room.doors[index];
    const auto shape = doors[index].shape(door);
    if (!overlaps(there, shape) || overlaps(here, shape)) continue;
    doors[index].push(door, enemy.direction, push);
    return true;
  }
  return moveEnemy(world, enemy, delta);
}

void stepKnockedOut(const EnemyEnvironment& world, EnemyState& enemy, std::vector<DoorState>& doors) {
  const auto& room = world.room;
  // objHoboKnockedOut turns its mask with the slide, so at a wall it can reach into it. Then it moves back out and lies
  // still. move_outside_solid takes it 8 pixels a step until it is free, and a turned mask in a corner needs two steps.
  if (enemy.kind == EnemyKind::Hobo && !freePosition(world, enemyShape(room, enemy, enemy.position))) {
    leaveWall(world, enemy, enemy.direction - 180, 16);
    enemy.speed = 0;
  }
  if (enemy.speed > 0) {
    if (slideBody(world, enemy, doors)) {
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
void sip(const Room& room, EnemyState& enemy) {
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

void advanceAttack(const Room& room, EnemyState& enemy) {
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

// scrGoGetWeapon looks past furniture but not through a window, because nobody gets through its frame.
bool behindWindow(const Room& room, const EnemyState& enemy, glm::vec2 target) {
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
                 RoomState& state) {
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

// Nobody leaves the house any more when the player is in it. Whoever is still outside then may come in.
std::span<const CollisionBox> exitsFor(const Room& room, const RoomState& state, const EnemyState& enemy) {
  constexpr f32 near = 48;
  const auto& exits = state.shutExits;
  if (!std::ranges::any_of(exits, [&](const CollisionBox& exit) { return glm::distance(exit.center(), enemy.position) < near; })) return {};
  const auto shape = enemyShape(room, enemy, enemy.position);
  // Somebody inside can reach into the way out with his body, for instance when he falls and his mask grows and turns.
  // He must not slide out through it.
  const auto comesIn = [&](const CollisionBox& exit) {
    const auto barrier = std::ranges::find(room.exitBarriers, exit, &ExitBarrier::bounds);
    const CollisionBox middle{enemy.position.x, enemy.position.y, enemy.position.x, enemy.position.y};
    return barrier == room.exitBarriers.end() || !barrier->behind(middle);
  };
  const bool passes = std::ranges::any_of(exits, [&](const CollisionBox& exit) { return overlaps(shape, exit) && comesIn(exit); });
  if (passes || (room.street && room.street->contains(enemy.position))) return {};
  return exits;
}

// A body slides until it lies still, and then it bleeds.
void stepCorpse(const EnemyEnvironment& world, EnemyState& enemy, RoomState& state) {
  if (enemy.speed > 0) {
    if (slideBody(world, enemy, state.doors)) {
      enemy.speed = std::max(0.0F, enemy.speed - 0.1F);
    } else {
      enemy.speed = 0;
    }
  }
  if (!stepDying(world, enemy, state) && enemy.speed == 0 && !enemy.bled) {
    enemy.bled = true;
    bleedCorpse(state.effects, *enemy.corpse, static_cast<i32>(enemy.frame), enemy.position, enemy.direction, enemy.scaleY);
  }
}

// These do not inherit objEnemy and follow only their own rules. Returns false for everybody else.
bool stepStranger(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, RoomState& state, MissionScore& score) {
  if (enemy.kind == EnemyKind::Ambusher) stepAmbusher(world, enemy, player, state);
  else if (isWaiter(enemy)) stepWaiter(world, enemy, player, state);
  else if (isGuest(enemy.kind)) stepGuest(world, enemy, player);
  else if (enemy.kind == EnemyKind::Chief) stepChief(world, enemy, player, state, score);
  // objESubwayStatic has its own encounter and only stands there.
  else return enemy.kind == EnemyKind::Briefcase;
  return true;
}

// The man who smokes breathes out, and the one who talks on the phone drops it when he sees the player.
void stepPastime(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, RoomState& state) {
  const auto frame = enemy.frame;
  const bool phones = enemy.kind == EnemyKind::Phoning;
  stepIdle(world, enemy, player, state.random);
  if (enemy.kind == EnemyKind::Smoke && enemy.frame < frame) exhaleSmoke(state.effects, enemy.position, enemy.direction);
  if (phones && enemy.kind != EnemyKind::Phoning) dropPhone(state.effects, enemy.position);
}

// What he does on his feet. Dogs have their own step.
void behave(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, RoomState& state) {
  const bool hobo = enemy.kind == EnemyKind::Hobo;
  if (enemy.mode == EnemyMode::Surrender) enemy.frame = std::min(5.0F, enemy.frame + 0.15F);
  else if (enemy.kind == EnemyKind::Sitting || enemy.kind == EnemyKind::Drinking) stepSitting(world, enemy, player, state.random);
  else if (enemy.kind == EnemyKind::Doorman) stepDoorman(world, enemy, player);
  else if (isIdle(enemy)) stepPastime(world, enemy, player, state);
  else if (enemy.kind == EnemyKind::Unarmed || (hobo && enemy.weapon == WeaponKind::None)) stepUnarmed(world, enemy, player, state);
  else if (isGun(enemy.weapon)) stepGunman(world, enemy, player, state);
  else stepMelee(world, enemy, player);
}

// The player stands this far in front of him, and nothing is between them.
bool reaches(const EnemyEnvironment& world, const EnemyState& enemy, glm::vec2 player, f32 distance) {
  return overlaps(enemyShape(world.room, enemy, enemy.position + distance * directionVector(enemy.direction)), collisionShape(world.room.playerMask, player)) &&
         lineClear(world, enemy.position, player);
}

std::optional<EnemyHit> strikeAsHobo(const EnemyEnvironment& world, const EnemyState& hobo, glm::vec2 player) {
  // objHobo only hits with its forward probe while the attack plays at full speed.
  if (!hobo.attacking || hobo.speed != 0 || !reaches(world, hobo, player, 8)) return std::nullopt;
  return EnemyHit{hobo.weapon, hobo.position};
}

std::optional<EnemyHit> strikeAsBrute(const EnemyEnvironment& world, const EnemyState& brute, glm::vec2 player, RoomState& state, bool lethal) {
  if (!brute.attacking || !reaches(world, brute, player, 16)) return std::nullopt;
  if (lethal && brute.police) {
    // An inspector has an electric shocker.
    addSparks(state.effects, brute.position + 16.0F * directionVector(brute.direction - 35 * brute.scaleY));
    state.sounds.push_back(Sound::Electric);
  }
  return EnemyHit{WeaponKind::None, brute.position};
}

// Whoever runs into the player with a melee weapon hits him.
std::optional<EnemyHit> strikeInCharge(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player, RoomState& state) {
  if (enemy.knockedOut || enemy.mode != EnemyMode::Charge || enemy.weapon == WeaponKind::None || isGun(enemy.weapon)) return std::nullopt;
  // objEnemyMelee and objEnemyMeleeStationary check their body mask at the current
  // position and eight pixels ahead after the melee step. A confirmed contact kills.
  const auto playerShape = collisionShape(world.room.playerMask, player);
  const auto ahead = enemy.position + 8.0F * directionVector(enemy.direction);
  if (!overlaps(enemyShape(world.room, enemy, enemy.position), playerShape) && !overlaps(enemyShape(world.room, enemy, ahead), playerShape)) return std::nullopt;
  if (!enemy.attacking) {
    startAttack(enemy);
    state.sounds.push_back(Sound::Swing);
  }
  enemy.speed = 0;
  return EnemyHit{enemy.weapon, enemy.position};
}

// The player has slammed this door into him.
void slamDoor(const Room& room, EnemyState& enemy, usize index, RoomState& state, MissionScore& score, i32 exposure) {
  const auto& door = room.doors[index];
  score.record(armed(enemy) ? CombatAward::DoorSlam : CombatAward::UnarmedDoorSlam, door.draw.position, exposure);
  // objDoorH gives a bat to everybody who idles behind a door at the entrance of the club, as in the Metro, and in the washroom of the mafia.
  if ((room.id == RoomId::ClubEntrance || room.id == RoomId::MafiaClubFloor3) && door.horizontal && isIdle(enemy)) enemy.weapon = WeaponKind::None;
  knockOut(enemy, door, state.doors[index], state.weapons, state.random);
  if (state.lethalDoors) {
    const auto sprite = randomInt(state.random, 0, 2) == 2 ? EnemySprite::FrontBlunt : EnemySprite::BackBlunt;
    if (enemy.police) dropHat(state.effects, false, enemy.position, enemy.direction);
    killEnemy(enemy, sprite, randomInt(state.random, 4, 14), enemy.direction, enemy.speed);
  }
  shakeCamera(state.effects, 6);
  flashBackground(state.effects, 12, false);
  state.sounds.push_back(Sound::DoorHit);
}

// He opens the doors on his way, or one of them knocks him out.
void touchDoors(const Room& room, EnemyState& enemy, RoomState& state, MissionScore& score, i32 exposure) {
  const bool strong = enemy.kind == EnemyKind::Dog || enemy.kind == EnemyKind::Brute;
  const auto shape = enemyShape(room, enemy, enemy.position);
  for (usize index = 0; index < state.doors.size(); ++index) {
    auto& door = state.doors[index];
    const bool quiet = std::abs(door.swingSpeed) < DoorState::quietSpeed;
    const auto contact = door.contactEnemy(room.doors[index], enemy.position, shape, strong);
    if (contact == DoorState::EnemyContact::Opened && quiet) state.sounds.push_back(Sound::DoorOpen);
    if (contact != DoorState::EnemyContact::KnockedOut) continue;
    slamDoor(room, enemy, index, state, score, exposure);
    return;
  }
}

// One step of a dog or of somebody on his feet. Returns the blow if he hits the player.
std::optional<EnemyHit> stepFighter(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, RoomState& state, MissionScore& score, i32 exposure, bool lethal) {
  std::optional<EnemyHit> hit;
  const bool attacked = enemy.attacking;
  if (enemy.kind != EnemyKind::Dog) behave(world, enemy, player, state);
  else if (stepDog(world, enemy, player, state)) hit = EnemyHit{.weapon = WeaponKind::None, .attacker = enemy.position, .dog = static_cast<usize>(&enemy - state.enemies.data())};
  if (!attacked && enemy.attacking) state.sounds.push_back(Sound::Swing);
  // objHobo does not touch doors and has no charge.
  if (enemy.kind == EnemyKind::Hobo) return player ? strikeAsHobo(world, enemy, *player) : std::nullopt;
  if (enemy.kind == EnemyKind::Brute && player) hit = strikeAsBrute(world, enemy, *player, state, lethal);
  touchDoors(world.room, enemy, state, score, exposure);
  return hit || !player ? hit : strikeInCharge(world, enemy, *player, state);
}

}

void hearShot(const Room& room, glm::vec2 player, RoomState& state) {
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

std::optional<EnemyHit> stepEnemies(const Room& room, std::optional<glm::vec2> player,
                                  RoomState& state, MissionScore& score, bool lethal) {
  const EnemyEnvironment house{room, room.geometry(state), state.doors};
  const i32 exposure = exposureFactor(state);
  std::optional<EnemyHit> hit;
  stepWeapons(house, state, score);
  for (auto& enemy : state.enemies) {
    if (!enemy.active || enemy.executing) continue;
    const EnemyEnvironment world{room, house.geometry, state.doors, true, exitsFor(room, state, enemy), state.hardToSpot ? 100.0F : 220.0F};
    if (enemy.corpse) {
      stepCorpse(world, enemy, state);
    } else if (enemy.knockedOut) {
      stepKnockedOut(world, enemy, state.doors);
    } else if (!stepStranger(world, enemy, player, state, score) && (enemy.kind != EnemyKind::Brute || bleed(enemy, state, score))) {
      const auto blow = stepFighter(world, enemy, player, state, score, exposure, lethal);
      if (!hit) hit = blow;
      // The others do not see a player whom this one has killed.
      if (blow && lethal) player.reset();
    }
  }
  return hit;
}

}
