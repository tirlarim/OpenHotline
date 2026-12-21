#include "Angles.hpp"
#include "EnemyRules.hpp"
#include <algorithm>
#include <cmath>

// Enemies who do not lie still after the hit that kills them.
namespace oh {
namespace {

// How fast an animation of this kind moves on in each step.
constexpr f32 frameSpeed = 0.15F;

// objECrawl drags himself along in jerks and turns at walls. He never dies by himself.
void crawl(const EnemyEnvironment& world, EnemyState& enemy) {
  const auto frames = static_cast<f32>(world.room.enemyAssets.art(EnemySprite::Crawl).frames.size());
  enemy.frame = std::fmod(enemy.frame + frameSpeed, frames);
  const bool pulls = (enemy.frame > 0 && enemy.frame < 3) || (enemy.frame > 5 && enemy.frame < 9) || enemy.frame > 12;
  if (!pulls) return;
  const auto blocked = [&](f32 distance) {
    const auto shape = enemyShape(world.room, enemy, enemy.position + distance * directionVector(enemy.direction));
    if (!freePosition(world, shape)) return true;
    for (usize door = 0; door < world.doors.size(); ++door) {
      if (overlaps(shape, world.doors[door].shape(world.room.doors[door]))) return true;
    }
    return false;
  };
  if (blocked(16)) enemy.direction += 4;
  // objECrawl has no collision event, so nothing stops him. Here he keeps out of a wall that he has not reached, but his
  // mask turns with him and can reach into one where he lies. If that held him, he would turn on the spot for good.
  if (!blocked(0.5F) || blocked(0)) enemy.position += 0.5F * directionVector(enemy.direction);
}

}

EnemySprite rareDeath(EnemySprite sprite, std::mt19937& random) {
  // GMX rolls round(random(24)) for each of these.
  const auto rolls = [&](i32 sides) { return randomInt(random, 0, sides - 1) == 0; };
  switch (sprite) {
    case EnemySprite::BackBlunt: return rolls(11) ? EnemySprite::Crawl : rolls(24) ? EnemySprite::BackCracked : sprite;
    case EnemySprite::BackShotgun: return rolls(24) ? EnemySprite::BackVomit : rolls(24) ? EnemySprite::BackJerk : sprite;
    case EnemySprite::BackRifle: return rolls(24) ? EnemySprite::BackHeadshot : sprite;
    default: return sprite;
  }
}

bool stepDying(const EnemyEnvironment& world, EnemyState& enemy, RoomState& state) {
  auto& random = state.random;
  auto& effects = state.effects;
  const auto rolls = [&](i32 sides) { return randomInt(random, 0, sides - 1) == 0; };
  const auto wound = [&](f32 distance, f32 turn = 0) { return enemy.position + distance * directionVector(enemy.direction + turn); };
  const auto animate = [&](f32 last, f32 speed) { enemy.frame = std::min(last, enemy.frame + speed); };
  const auto sprite = *enemy.corpse;
  if (sprite == EnemySprite::BruteDying || sprite == EnemySprite::InspectorDying || sprite == EnemySprite::ChiefDying) {
    constexpr f32 hatFalls = 5;
    const auto frames = world.room.enemyAssets.art(sprite).frames.size();
    enemy.frame += frameSpeed;
    if (enemy.police && enemy.frame >= hatFalls && enemy.frame < hatFalls + frameSpeed) {
      dropHat(effects, true, wound(6, 180), enemy.direction + 180, 1.0F);
    }
    if (enemy.frame < static_cast<f32>(frames)) return true;
    const bool chief = sprite == EnemySprite::ChiefDying;
    enemy.corpse = chief ? EnemySprite::ChiefDead : enemy.police ? EnemySprite::InspectorDead : EnemySprite::BruteDead;
    enemy.frame = chief ? 0 : static_cast<f32>(bruteFrame(enemy, random));
    enemy.direction -= 180;
    enemy.speed = 0.5F;
    return true;
  }
  if (isGuest(enemy.kind)) {
    // The source stops one of these animations in the middle.
    animate(static_cast<f32>(world.room.enemyAssets.art(sprite).frames.size() - 1), 0.2F);
    return true;
  }
  if (sprite == EnemySprite::Crawl) {
    crawl(world, enemy);
    return true;
  }
  const bool moves = sprite == EnemySprite::BackThroat || sprite == EnemySprite::BackCracked || sprite == EnemySprite::BackVomit ||
                     sprite == EnemySprite::BackJerk || sprite == EnemySprite::BackHeadshot || sprite == EnemySprite::DeadScalded;
  if (!moves) return false;
  if (enemy.life < 0) enemy.life = randomInt(random, 100, 159);
  const bool alive = enemy.life > 0;
  if (alive) --enemy.life;
  switch (sprite) {
    case EnemySprite::BackThroat:
      if (!enemy.bled) addBloodPool(effects, wound(19));
      enemy.bled = true;
      if (alive) enemy.frame = std::fmod(enemy.frame + frameSpeed, 8.0F);
      if (alive && rolls(25)) sprayWound(effects, wound(19, 12 * enemy.scaleY), randomBetween(random, 0, 360));
      break;
    case EnemySprite::BackCracked:
      if (alive) enemy.frame = enemy.frame < 3.3F ? enemy.frame + frameSpeed : 0;
      else animate(9, frameSpeed);
      if (alive && rolls(30)) sprayWound(effects, wound(22), enemy.direction + randomBetween(random, -20, 20));
      break;
    case EnemySprite::DeadScalded:
      // He rubs his face, which still steams.
      if (alive) enemy.frame = enemy.frame < 7.3F ? enemy.frame + frameSpeed : 0;
      else animate(13, frameSpeed);
      if (enemy.life > 60 && chance(effects, 3)) addSteam(effects, wound(21));
      break;
    case EnemySprite::BackJerk:
      // He twitches after lying still for half of the usual time.
      if (alive) {
        enemy.life = std::max(0, enemy.life - 1);
        break;
      }
      if (enemy.frame < 6 && rolls(12)) sprayWound(effects, wound(21), enemy.direction + randomBetween(random, -30, 30));
      animate(6, frameSpeed);
      break;
    case EnemySprite::BackVomit:
      animate(26, frameSpeed);
      if (enemy.bled || enemy.frame < 19) break;
      enemy.bled = true;
      addBloodPool(effects, wound(7, -enemy.scaleY));
      for (i32 index = 0; index < 5; ++index) {
        sprayWound(effects, wound(7, -15 - enemy.scaleY), enemy.direction + 90 * enemy.scaleY + randomBetween(random, -40, 40));
      }
      break;
    default:
      animate(19, 0.2F);
      if (enemy.bled || enemy.frame < 13) break;
      enemy.bled = true;
      addBloodPool(effects, wound(40));
      for (i32 index = 0; index < 5; ++index) sprayWound(effects, wound(45), enemy.direction + randomBetween(random, -40, 40));
      break;
  }
  return true;
}

}
