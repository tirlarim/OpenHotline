#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Gunfire.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

// objPlayerShieldMouse: the player holds an enemy in front of himself.
namespace openhotline {
namespace {

// The number of hits that the body takes. It becomes too heavy to carry long before that.
constexpr i32 freshBody = 10;
constexpr i32 lightestDeadWeight = 8;
constexpr f32 snapSpeed = 0.2F;
constexpr f32 snapSound = 3;

}

const ShieldArt& WalkSession::shieldArt() const {
  return inventory_.weapon == WeaponKind::Pistol ? room_->pistolShield : room_->shotgunShield;
}

void WalkSession::takeShield(usize enemy) {
  state_.enemies[enemy].active = false;
  shield_ = Shield{.enemy = enemy, .strength = freshBody};
  velocity_ = {0, 0};
  attacking_ = false;
  secondaryHold_ = 0;
  reload_ = 0;
  lock_.reset();
}

void WalkSession::dropShield(EnemySprite sprite, i32 frame, f32 direction, f32 speed) {
  auto& body = state_.enemies[shield_->enemy];
  body.active = true;
  // The body slides out of the arms to the right, up to the next wall.
  const auto aside = directionVector(facing_ - 45);
  body.position = position_;
  for (i32 pixel = 0; pixel < 12 && placeFree(body.position + aside); ++pixel) body.position += aside;
  killEnemy(body, sprite, frame, direction, speed);
  // The source loses the gun here unless the player breaks the neck, because it sets the wrong variable.
  shield_.reset();
  // The press that let him go does not throw or take a weapon.
  secondaryHold_ = std::numeric_limits<i32>::max();
  wounded_ = false;
  reload_ = 20;
}

void WalkSession::stepShield(const WalkInput& input) {
  auto& shield = *shield_;
  auto& random = state_.random;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(random); };
  const auto choose = [&](i32 last) { return std::uniform_int_distribution<i32>(0, last)(random); };
  if (reload_ > 0) --reload_;

  if (shield.fallDelay && --*shield.fallDelay <= 0) {
    const bool front = choose(2) == 2;
    const auto sprite = shield.blasted ? (front ? EnemySprite::FrontShotgun : EnemySprite::BackShotgun)
                                       : (front ? EnemySprite::FrontRifle : EnemySprite::BackRifle);
    dropShield(sprite, choose(shield.blasted ? 1 : 2), facing_ - 180, between(0, 1) + static_cast<f32>(shield.lastBullets) * 0.15F);
    return;
  }

  if (shield.snap) {
    const auto before = *shield.snap;
    *shield.snap += snapSpeed;
    if (before < snapSound && *shield.snap >= snapSound) state_.sounds.push_back(Sound::Neck);
    if (*shield.snap >= static_cast<f32>(shieldArt().snap.size())) {
      dropShield(EnemySprite::BackSnapped, 0, facing_, between(2, 3));
    }
    return;
  }

  if (shield.shot) {
    *shield.shot += 0.5F;
    if (*shield.shot >= static_cast<f32>(shieldArt().firstShot.size())) shield.shot.reset();
  }
  if ((input.attackHeld || input.attackPressed) && reload_ == 0 && !shield.shot && inventory_.ammo > 0) {
    --inventory_.ammo;
    const auto& gun = *playerGun(inventory_.weapon);
    reload_ = gun.reload;
    muzzleLight_ = gun.light;
    shield.shot = 0.0F;
    if (isLoud(inventory_.weapon)) hearShot(*room_, position_, state_);
    fireGun(*room_, inventory_.weapon, position_, facing_, 1, state_, true);
  }
  if (!input.secondaryPressed) return;
  if (shield.strength < lightestDeadWeight) dropShield(EnemySprite::BackRifle, choose(3), facing_, between(2, 3));
  else shield.snap = 0.0F;
}

void WalkSession::moveWithShield(glm::vec2 direction) {
  auto& shield = *shield_;
  // Two hits are enough to turn the enemy into dead weight.
  if (shield.strength < freshBody - 1 || shield.snap) return;
  constexpr f32 speed = 2;
  velocity_ = speed * glm::sign(direction);
  moveAxis(true, speed);
  moveAxis(false, speed);
  velocity_ = {0, 0};
  if (direction == glm::vec2(0)) return;
  strideDirection_ = directionOf(direction);
  shield.stride += 0.25F * (std::abs(glm::sign(direction.x)) + std::abs(glm::sign(direction.y)));
}

void WalkSession::takeBulletsWithShield(const BulletHit& hit) {
  auto& shield = *shield_;
  shield.lastBullets = hit.bullets;
  if (--shield.strength == 0) shield.fallDelay = 5;
  // A whole load of shot tears the body out of the arms.
  if (hit.bullets > 4 && !shield.blasted) {
    shield.blasted = true;
    shield.fallDelay = 1;
  }
  // The body stops everything that comes from within 60 degrees of the front.
  if (std::abs(std::remainder(hit.direction - (facing_ - 180), 360.0F)) <= 60) return;
  const bool wounded = hit.bullets == 1 && std::uniform_int_distribution<i32>(0, 1)(state_.random) == 0;
  if (wounded) {
    spillBlood(state_.effects, position_, hit.direction, {.sprays = 2, .drops = 1, .clouds = 1});
    return;
  }
  const auto turn = std::uniform_real_distribution<f32>(-8, 8)(state_.random);
  const auto speed = std::uniform_real_distribution<f32>(1.5F, 2.5F)(state_.random) + static_cast<f32>(hit.bullets) * 0.15F;
  dropShield(hit.bullets > 1 ? EnemySprite::BackShotgun : EnemySprite::BackRifle, std::uniform_int_distribution<i32>(0, 3)(state_.random),
             hit.direction + turn, speed);
  // Nothing protects him any more.
  wounded_ = true;
  takeBullets(hit);
}

void WalkSession::appendShieldDraws(std::vector<SpriteDraw>& draws) const {
  const auto& shield = *shield_;
  const auto& art = shieldArt();
  const auto depth = art.walk.front().depth;
  appendLight(draws, position_, depth, 0, muzzleLight_);
  const auto stride = static_cast<usize>(shield.stride);
  auto legs = room_->legs[stride % room_->legs.size()];
  auto otherLegs = room_->enemyAssets.legs[stride % room_->enemyAssets.legs.size()];
  const bool lastBarrel = inventory_.ammo == 1;
  auto body = shield.snap ? art.snap[std::min(static_cast<usize>(*shield.snap), art.snap.size() - 1)] :
              shield.shot ? (lastBarrel ? art.firstShot : art.secondShot)[std::min(static_cast<usize>(*shield.shot), art.firstShot.size() - 1)] :
                            art.walk[static_cast<usize>(shield.stride * 0.4F) % art.walk.size()];
  legs.position = body.position = position_;
  otherLegs.position = position_ + 7.0F * directionVector(facing_ - 45);
  legs.rotation = otherLegs.rotation = strideDirection_;
  body.rotation = facing_;
  legs.depth = otherLegs.depth = depth;
  const std::array poses{legs, otherLegs, body};
  for (auto pose : poses) {
    pose.position += glm::vec2(1, 1);
    pose.color = 0x80000000;
    draws.push_back(std::move(pose));
  }
  for (const auto& pose : poses) draws.push_back(pose);
  if (!masked_) return;
  // These poses have no places of their own for the mask. GMX moves it as on a walk.
  const auto frame = shield.snap ? *shield.snap : shield.shot ? *shield.shot : std::fmod(shield.stride * 0.4F, static_cast<f32>(art.walk.size()));
  auto mask = room_->masks.at(static_cast<usize>(mask_));
  mask.origin -= maskOffset(MaskPose::Walk, static_cast<usize>(frame));
  mask.position = position_;
  mask.rotation = facing_;
  mask.depth = depth;
  auto shade = mask;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x40000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(mask));
}

}
