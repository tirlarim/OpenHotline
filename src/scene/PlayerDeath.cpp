#include "PlayerCombat.hpp"
#include "Angles.hpp"
#include "PlayerMovement.hpp"
#include "Results.hpp"

// How the player is hit and dies.
namespace oh {
namespace {

void dieOfBite(Player& player, const PlayerWorld& world, const EnemyHit& hit) {
  auto& random = world.state.random;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(random); };
  const auto direction = directionOf(player.position - hit.attacker);
  if (player.shield) {
    // The enemy in the arms only falls down again.
    auto& body = world.state.enemies[player.shield->enemy];
    dropShield(player, world, EnemySprite::BackBlunt, 0, player.facing, between(2, 3));
    body.corpse.reset();
    body.knockedOut = true;
    body.frame = 1;
    body.recovery = between(100, 220);
  }
  fall(player, world.room, world.state, 5, 0, direction, between(2.5F, 3.5F), 1);
  if (player.inventory.weapon != WeaponKind::None) {
    const auto dropDirection = direction + between(-25, 25);
    world.state.weapons.push_back(spawnWeaponDrop(player.inventory.weapon, player.position, dropDirection, between(2, 3), player.inventory.ammo, random));
    player.inventory = {};
  }
  spillBlood(world.state.effects, player.position, direction);
  if (player.masked) dropMask(world.state.effects, player.position, direction, player.mask);
  else if (world.room.rider) dropHelmet(world.state.effects, player.position, direction);
  world.state.sounds.push_back(Sound::DogBite);
  auto& dog = world.state.enemies[*hit.dog];
  dog.mode = EnemyMode::Eat;
  dog.path.clear();
  dog.speed = 0;
  dog.frame = 0;
  dog.recovery = 1;
}

// Whether the player can take one more single bullet.
bool survivesBullet(const Player& player, const PlayerWorld& world) {
  // The game promises this to whoever wears these masks. In the original of 2012 every other bullet was enough even then.
  if (player.masked && player.mask == earlMask) return player.wounds < Player::maxWounds;
  if (player.wounds > 0) return false;
  if (player.masked && player.mask == rufusMask) return true;
  // As in the original of 2012, one player in two has the energy for a single bullet, and even then every other bullet is
  // enough. The biker always has the energy.
  return std::uniform_int_distribution<i32>(0, world.room.rider ? 1 : 3)(world.state.random) == 0;
}

}

void fall(Player& player, const Room& room, RoomState& state, usize sprite, usize frame, f32 direction, f32 speed, f32 scaleY) {
  player.lock.reset();
  player.death = Player::Death{sprite, frame % room.deathFrames[sprite].size(), direction, speed, scaleY};
  if (player.execution) {
    state.enemies[player.execution->target].executing = false;
    player.execution.reset();
  }
  player.attacking = false;
  player.velocity = {0, 0};
}

void die(Player& player, const PlayerWorld& world, const EnemyHit& hit) {
  if (hit.dog) {
    dieOfBite(player, world, hit);
    return;
  }
  // scrPlayerDieMelee uses a cut frame for knives, or a front/back blunt frame for other melee weapons.
  const bool cut = hit.weapon == WeaponKind::Knife;
  const auto sprite = cut ? usize{2} :
      (std::uniform_int_distribution<i32>(0, 2)(world.state.random) == 2 ? usize{1} : usize{0});
  const auto frame = cut ? std::uniform_int_distribution<i32>(2, 4)(world.state.random)
                         : std::uniform_int_distribution<i32>(4, 14)(world.state.random);
  const auto delta = player.position - hit.attacker;
  const auto direction = directionOf(delta);
  const auto speed = std::uniform_real_distribution<f32>(1.5F, 2.5F)(world.state.random);
  const auto side = std::uniform_int_distribution<i32>(0, 1)(world.state.random) == 0 ? -1.0F : 1.0F;
  if (player.shield) {
    // The enemy in the arms falls with the player.
    const auto turn = std::uniform_real_distribution<f32>(-8, 8)(world.state.random);
    dropShield(player, world, EnemySprite::BackBlunt, std::uniform_int_distribution<i32>(4, 9)(world.state.random), direction + turn, speed);
  }
  fall(player, world.room, world.state, sprite, static_cast<usize>(frame), direction, speed, side);
  if (player.inventory.weapon != WeaponKind::None) {
    // scrPlayerDieMelee releases the held weapon at the player, in the direction of the hit.
    const auto dropDirection = direction + std::uniform_real_distribution<f32>(-25, 25)(world.state.random);
    const auto dropSpeed = std::uniform_real_distribution<f32>(2, 3)(world.state.random);
    world.state.weapons.push_back(spawnWeaponDrop(player.inventory.weapon, player.position, dropDirection, dropSpeed,
                                             player.inventory.ammo, world.state.random));
    player.inventory = {};
  }
  spillBlood(world.state.effects, player.position, direction);
  if (player.masked) dropMask(world.state.effects, player.position, direction, player.mask);
  else if (world.room.rider && !cut) dropHelmet(world.state.effects, player.position, direction);
  shakeCamera(world.state.effects, 10);
  world.state.sounds.push_back(cut ? Sound::Cut : Sound::Hit);
}

void takeBullets(Player& player, const PlayerWorld& world, const BulletHit& hit) {
  shakeCamera(world.state.effects, 10);
  spillBlood(world.state.effects, player.position, hit.direction, {.sprays = 2 * hit.bullets, .drops = 1 + hit.bullets / 2, .clouds = hit.bullets});
  if (hit.bullets == 1 && survivesBullet(player, world)) {
    ++player.wounds;
    return;
  }
  // The frame, the speed and the side come from objPlayerMouse and objPlayerDead. The gun is gone with the player.
  const auto frame = std::uniform_int_distribution<usize>(1, 4)(world.state.random);
  const auto speed = std::uniform_real_distribution<f32>(1.5F, 2.5F)(world.state.random) + static_cast<f32>(hit.bullets) * 0.15F;
  const auto side = std::uniform_int_distribution<i32>(0, 1)(world.state.random) == 0 ? -1.0F : 1.0F;
  fall(player, world.room, world.state, hit.bullets > 1 ? 3 : 4, frame, hit.direction, speed, side);
  player.death->shot = true;
  player.inventory = {};
  if (player.masked) dropMask(world.state.effects, player.position, hit.direction, player.mask);
}

void feedDogs(const Player& player, RoomState& state) {
  for (auto& dog : state.enemies) {
    if (dog.mode != EnemyMode::Eat || dog.recovery == 0) continue;
    dog.direction = player.death->direction;
    dog.position = player.position + 2.0F * directionVector(dog.direction);
    if (player.death->speed > 0) continue;
    dog.recovery = 0;
    state.sounds.insert(state.sounds.end(), {Sound::Bones, Sound::DogTear, Sound::Hit});
  }
}

}
