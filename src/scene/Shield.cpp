#include "RoomSession.hpp"
#include "Angles.hpp"
#include "Gunfire.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Results.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

// objPlayerShieldMouse: the player holds an enemy in front of himself.
namespace oh {
namespace {

// The number of hits that the body takes. It becomes too heavy to carry long before that.
constexpr i32 freshBody = 10;
constexpr i32 lightestDeadWeight = 8;
constexpr f32 snapSpeed = 0.2F;
constexpr f32 snapSound = 3;

const ShieldArt& shieldArt(const Player& player, const Room& room) {
  return room.shields[weaponSlot(player.inventory.weapon)];
}

}

void takeShield(Player& player, const PlayerWorld& world, usize enemy) {
  world.state.enemies[enemy].active = false;
  player.shield = Player::Shield{.enemy = enemy, .strength = freshBody};
  player.velocity = {0, 0};
  player.attacking = false;
  player.secondaryHold = 0;
  player.reload = 0;
  player.lock.reset();
}

void dropShield(Player& player, const PlayerWorld& world, EnemySprite sprite, i32 frame, f32 direction, f32 speed) {
  auto& body = world.state.enemies[player.shield->enemy];
  body.active = true;
  // The body slides out of the arms to the right, up to the next wall.
  const auto aside = directionVector(player.facing - 45);
  body.position = player.position;
  for (i32 pixel = 0; pixel < 12 && placeFree(player, world.ground(), body.position + aside); ++pixel) body.position += aside;
  killEnemy(body, sprite, frame, direction, speed);
  // The source loses the gun here unless the player breaks the neck, because it sets the wrong variable.
  player.shield.reset();
  // The press that let him go does not throw or take a weapon.
  player.secondaryHold = std::numeric_limits<i32>::max();
  player.wounds = 0;
  player.reload = 20;
}

void stepShield(Player& player, const PlayerWorld& world, const PlayerInput& input) {
  auto& shield = *player.shield;
  auto& random = world.state.random;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(random); };
  const auto choose = [&](i32 last) { return std::uniform_int_distribution<i32>(0, last)(random); };
  if (player.reload > 0) --player.reload;

  if (shield.fallDelay && --*shield.fallDelay <= 0) {
    const bool front = choose(2) == 2;
    const auto sprite = shield.blasted ? (front ? EnemySprite::FrontShotgun : EnemySprite::BackShotgun)
                                       : (front ? EnemySprite::FrontRifle : EnemySprite::BackRifle);
    dropShield(player, world, sprite, choose(shield.blasted ? 1 : 2), player.facing - 180, between(0, 1) + static_cast<f32>(shield.lastBullets) * 0.15F);
    return;
  }

  if (shield.snap) {
    const auto before = *shield.snap;
    *shield.snap += snapSpeed;
    if (before < snapSound && *shield.snap >= snapSound) world.state.sounds.push_back(Sound::Neck);
    if (*shield.snap >= static_cast<f32>(shieldArt(player, world.room).snap.size())) {
      dropShield(player, world, EnemySprite::BackSnapped, 0, player.facing, between(2, 3));
    }
    return;
  }

  if (shield.shot) {
    *shield.shot += playerGun(player.inventory.weapon)->frameSpeed;
    if (*shield.shot >= static_cast<f32>(shieldArt(player, world.room).firstShot.size())) shield.shot.reset();
  }
  if ((input.attackHeld || input.attackPressed) && player.reload == 0 && !shield.shot && player.inventory.ammo > 0) {
    --player.inventory.ammo;
    const auto& gun = *playerGun(player.inventory.weapon);
    player.reload = gun.reload;
    player.muzzleLight = gun.light;
    shield.shot = 0.0F;
    if (isLoud(player.inventory.weapon)) hearShot(world.room, player.position, world.state);
    fireGun(world.room, player.inventory.weapon, player.position, player.facing, 1, world.state, true);
  }
  if (!input.secondaryPressed) return;
  if (shield.strength < lightestDeadWeight) dropShield(player, world, EnemySprite::BackRifle, choose(3), player.facing, between(2, 3));
  else shield.snap = 0.0F;
}

void moveWithShield(Player& player, const Ground& ground, glm::vec2 direction) {
  auto& shield = *player.shield;
  // Two hits are enough to turn the enemy into dead weight.
  if (shield.strength < freshBody - 1 || shield.snap) return;
  constexpr f32 speed = 2;
  player.velocity = speed * glm::sign(direction);
  moveAxis(player, ground, true, speed, direction);
  moveAxis(player, ground, false, speed, direction);
  player.velocity = {0, 0};
  if (direction == glm::vec2(0)) return;
  player.strideDirection = directionOf(direction);
  shield.stride += 0.25F * (std::abs(glm::sign(direction.x)) + std::abs(glm::sign(direction.y)));
}

void takeBulletsWithShield(Player& player, const PlayerWorld& world, const BulletHit& hit) {
  auto& shield = *player.shield;
  shield.lastBullets = hit.bullets;
  if (--shield.strength == 0) shield.fallDelay = 5;
  // A whole load of shot tears the body out of the arms.
  if (hit.bullets > 4 && !shield.blasted) {
    shield.blasted = true;
    shield.fallDelay = 1;
  }
  // The body stops everything that comes from within 60 degrees of the front.
  if (std::abs(std::remainder(hit.direction - (player.facing - 180), 360.0F)) <= 60) return;
  const bool wounded = hit.bullets == 1 && std::uniform_int_distribution<i32>(0, 1)(world.state.random) == 0;
  if (wounded) {
    spillBlood(world.state.effects, player.position, hit.direction, {.sprays = 2, .drops = 1, .clouds = 1});
    return;
  }
  const auto turn = std::uniform_real_distribution<f32>(-8, 8)(world.state.random);
  const auto speed = std::uniform_real_distribution<f32>(1.5F, 2.5F)(world.state.random) + static_cast<f32>(hit.bullets) * 0.15F;
  dropShield(player, world, hit.bullets > 1 ? EnemySprite::BackShotgun : EnemySprite::BackRifle, std::uniform_int_distribution<i32>(0, 3)(world.state.random),
             hit.direction + turn, speed);
  // Nothing protects him any more.
  player.wounds = Player::maxWounds;
  takeBullets(player, world, hit);
}

void RoomSession::appendShieldDraws(std::vector<SpriteDraw>& draws) const {
  const auto& shield = *player_.shield;
  const auto& art = shieldArt(player_, *room_);
  const auto depth = art.walk.front().depth;
  appendLight(draws, state_.effects, player_.position, depth, 0, player_.muzzleLight);
  const auto stride = static_cast<usize>(shield.stride);
  auto legs = room_->legs[stride % room_->legs.size()];
  auto otherLegs = room_->enemyAssets.legs[stride % room_->enemyAssets.legs.size()];
  const bool lastBarrel = player_.inventory.ammo == 1;
  auto body = shield.snap ? art.snap[std::min(static_cast<usize>(*shield.snap), art.snap.size() - 1)] :
              shield.shot ? (lastBarrel ? art.firstShot : art.secondShot)[std::min(static_cast<usize>(*shield.shot), art.firstShot.size() - 1)] :
                            art.walk[static_cast<usize>(shield.stride * 0.4F) % art.walk.size()];
  legs.position = body.position = player_.position;
  otherLegs.position = player_.position + 7.0F * directionVector(player_.facing - 45);
  legs.rotation = otherLegs.rotation = player_.strideDirection;
  body.rotation = player_.facing;
  legs.depth = otherLegs.depth = depth;
  const std::array poses{legs, otherLegs, body};
  for (auto pose : poses) {
    pose.position += glm::vec2(1, 1);
    pose.color = 0x80000000;
    draws.push_back(std::move(pose));
  }
  for (const auto& pose : poses) draws.push_back(pose);
  if (!player_.masked) return;
  // These poses have no places of their own for the mask. GMX moves it as on a walk.
  const auto frame = shield.snap ? *shield.snap : shield.shot ? *shield.shot : std::fmod(shield.stride * 0.4F, static_cast<f32>(art.walk.size()));
  auto mask = room_->masks.at(static_cast<usize>(player_.mask));
  mask.origin -= maskOffset(MaskPose::Walk, static_cast<usize>(frame));
  mask.position = player_.position;
  mask.rotation = player_.facing;
  mask.depth = depth;
  auto shade = mask;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x40000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(mask));
}

}
