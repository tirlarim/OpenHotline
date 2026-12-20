#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Gunfire.hpp"
#include "PlayerMovement.hpp"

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

}

const ShieldArt& WalkSession::shieldArt() const {
  return room_->shields[weaponSlot(player_.inventory.weapon)];
}

void WalkSession::takeShield(usize enemy) {
  state_.enemies[enemy].active = false;
  player_.shield = Player::Shield{.enemy = enemy, .strength = freshBody};
  player_.velocity = {0, 0};
  player_.attacking = false;
  player_.secondaryHold = 0;
  player_.reload = 0;
  player_.lock.reset();
}

void WalkSession::dropShield(EnemySprite sprite, i32 frame, f32 direction, f32 speed) {
  auto& body = state_.enemies[player_.shield->enemy];
  body.active = true;
  // The body slides out of the arms to the right, up to the next wall.
  const auto aside = directionVector(player_.facing - 45);
  body.position = player_.position;
  for (i32 pixel = 0; pixel < 12 && placeFree(player_, ground(), body.position + aside); ++pixel) body.position += aside;
  killEnemy(body, sprite, frame, direction, speed);
  // The source loses the gun here unless the player breaks the neck, because it sets the wrong variable.
  player_.shield.reset();
  // The press that let him go does not throw or take a weapon.
  player_.secondaryHold = std::numeric_limits<i32>::max();
  player_.wounds = 0;
  player_.reload = 20;
}

void WalkSession::stepShield(const WalkInput& input) {
  auto& shield = *player_.shield;
  auto& random = state_.random;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(random); };
  const auto choose = [&](i32 last) { return std::uniform_int_distribution<i32>(0, last)(random); };
  if (player_.reload > 0) --player_.reload;

  if (shield.fallDelay && --*shield.fallDelay <= 0) {
    const bool front = choose(2) == 2;
    const auto sprite = shield.blasted ? (front ? EnemySprite::FrontShotgun : EnemySprite::BackShotgun)
                                       : (front ? EnemySprite::FrontRifle : EnemySprite::BackRifle);
    dropShield(sprite, choose(shield.blasted ? 1 : 2), player_.facing - 180, between(0, 1) + static_cast<f32>(shield.lastBullets) * 0.15F);
    return;
  }

  if (shield.snap) {
    const auto before = *shield.snap;
    *shield.snap += snapSpeed;
    if (before < snapSound && *shield.snap >= snapSound) state_.sounds.push_back(Sound::Neck);
    if (*shield.snap >= static_cast<f32>(shieldArt().snap.size())) {
      dropShield(EnemySprite::BackSnapped, 0, player_.facing, between(2, 3));
    }
    return;
  }

  if (shield.shot) {
    *shield.shot += playerGun(player_.inventory.weapon)->frameSpeed;
    if (*shield.shot >= static_cast<f32>(shieldArt().firstShot.size())) shield.shot.reset();
  }
  if ((input.attackHeld || input.attackPressed) && player_.reload == 0 && !shield.shot && player_.inventory.ammo > 0) {
    --player_.inventory.ammo;
    const auto& gun = *playerGun(player_.inventory.weapon);
    player_.reload = gun.reload;
    player_.muzzleLight = gun.light;
    shield.shot = 0.0F;
    if (isLoud(player_.inventory.weapon)) hearShot(*room_, player_.position, state_);
    fireGun(*room_, player_.inventory.weapon, player_.position, player_.facing, 1, state_, true);
  }
  if (!input.secondaryPressed) return;
  if (shield.strength < lightestDeadWeight) dropShield(EnemySprite::BackRifle, choose(3), player_.facing, between(2, 3));
  else shield.snap = 0.0F;
}

void WalkSession::moveWithShield(glm::vec2 direction) {
  auto& shield = *player_.shield;
  // Two hits are enough to turn the enemy into dead weight.
  if (shield.strength < freshBody - 1 || shield.snap) return;
  constexpr f32 speed = 2;
  player_.velocity = speed * glm::sign(direction);
  moveAxis(player_, ground(), true, speed);
  moveAxis(player_, ground(), false, speed);
  player_.velocity = {0, 0};
  if (direction == glm::vec2(0)) return;
  player_.strideDirection = directionOf(direction);
  shield.stride += 0.25F * (std::abs(glm::sign(direction.x)) + std::abs(glm::sign(direction.y)));
}

void WalkSession::takeBulletsWithShield(const BulletHit& hit) {
  auto& shield = *player_.shield;
  shield.lastBullets = hit.bullets;
  if (--shield.strength == 0) shield.fallDelay = 5;
  // A whole load of shot tears the body out of the arms.
  if (hit.bullets > 4 && !shield.blasted) {
    shield.blasted = true;
    shield.fallDelay = 1;
  }
  // The body stops everything that comes from within 60 degrees of the front.
  if (std::abs(std::remainder(hit.direction - (player_.facing - 180), 360.0F)) <= 60) return;
  const bool wounded = hit.bullets == 1 && std::uniform_int_distribution<i32>(0, 1)(state_.random) == 0;
  if (wounded) {
    spillBlood(state_.effects, player_.position, hit.direction, {.sprays = 2, .drops = 1, .clouds = 1});
    return;
  }
  const auto turn = std::uniform_real_distribution<f32>(-8, 8)(state_.random);
  const auto speed = std::uniform_real_distribution<f32>(1.5F, 2.5F)(state_.random) + static_cast<f32>(hit.bullets) * 0.15F;
  dropShield(hit.bullets > 1 ? EnemySprite::BackShotgun : EnemySprite::BackRifle, std::uniform_int_distribution<i32>(0, 3)(state_.random),
             hit.direction + turn, speed);
  // Nothing protects him any more.
  player_.wounds = Player::maxWounds;
  takeBullets(hit);
}

void WalkSession::appendShieldDraws(std::vector<SpriteDraw>& draws) const {
  const auto& shield = *player_.shield;
  const auto& art = shieldArt();
  const auto depth = art.walk.front().depth;
  appendLight(draws, player_.position, depth, 0, player_.muzzleLight);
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
