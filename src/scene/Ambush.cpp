#include "WalkSession.hpp"

#include "Angles.hpp"

#include <algorithm>

// Killing somebody who does not lie knocked out: an enemy on his feet and one who crawls away.
namespace openhotline {
namespace {

constexpr f32 ambushSpeed = 0.25F;
constexpr f32 throatLength = 10.25F;
constexpr f32 snapLength = 12;

}

void WalkSession::letGoOfWeapon(f32 side) {
  if (inventory_.weapon == WeaponKind::None) return;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(state_.random); };
  const auto direction = facing_ + side * between(70, 110);
  const auto speed = between(1, 3);
  state_.weapons.push_back(spawnWeaponDrop(inventory_.weapon, position_ + 8.0F * directionVector(facing_ + side * 90), direction, speed,
                                           inventory_.ammo, state_.random));
  state_.weapons.back().used = true;
  inventory_.weapon = WeaponKind::None;
  inventory_.ammo = 0;
}

void WalkSession::beginAmbush(usize target, ExecutionStyle style, glm::vec2 place, f32 facing) {
  auto& enemy = state_.enemies[target];
  const auto previous = position_;
  position_ = place;
  facing_ = facing;
  velocity_ = {0, 0};
  attacking_ = false;
  secondaryHold_ = 0;
  enemy.executing = true;
  execution_ = Execution{.target = target, .frame = style == ExecutionStyle::Snap ? 1.0F : 0.0F, .previousPosition = previous, .style = style};
}

bool WalkSession::cutThroatOfEnemy() {
  if (inventory_.briefcase || reload_ > 0) return false;
  const auto ahead = directionVector(facing_);
  const auto reach = collisionShape(room_->playerMask, position_ + 12.0F * ahead);
  for (usize index = 0; index < state_.enemies.size(); ++index) {
    auto& enemy = state_.enemies[index];
    if (!combatTarget(enemy) || enemy.kind == EnemyKind::Dog || enemy.kind == EnemyKind::Brute || enemy.kind == EnemyKind::Chief || enemy.police) continue;
    const auto body = collisionShape(room_->enemyAssets.art(enemy.sprite()).mask, enemy.position, enemy.direction, {1, enemy.scaleY});
    if (!overlaps(reach, body) || !combatLineClear(*room_, state_, position_, enemy.position)) continue;
    // The source loses a rifle here, because its number is zero.
    const auto loot = seizeEnemy(enemy, state_, masked_ && mask_ == willemMask);
    letGoOfWeapon(1);
    beginAmbush(index, ExecutionStyle::Throat, position_ + 7.0F * ahead, facing_);
    execution_->loot = loot;
    shakeCamera(state_.effects, 4);
    state_.sounds.insert(state_.sounds.end(), {Sound::Throw, Sound::WallHit});
    return true;
  }
  return false;
}

bool WalkSession::snapNeckOfCrawler() {
  for (usize index = 0; index < state_.enemies.size(); ++index) {
    const auto& enemy = state_.enemies[index];
    if (!enemy.active || enemy.executing || enemy.corpse != EnemySprite::Crawl || glm::distance(position_, enemy.position) >= 12) continue;
    letGoOfWeapon(-1);
    beginAmbush(index, ExecutionStyle::Snap, enemy.position, enemy.direction);
    return true;
  }
  return false;
}

bool WalkSession::stepAmbush() {
  auto& execution = *execution_;
  auto& enemy = state_.enemies[execution.target];
  const auto before = execution.frame;
  execution.frame += ambushSpeed;
  const auto passes = [&](f32 frame) { return before < frame && execution.frame >= frame; };
  const bool throat = execution.style == ExecutionStyle::Throat;
  if (throat && passes(4)) {
    state_.sounds.push_back(Sound::Hit);
    burstOfBlood(state_.effects, position_ + 8.0F * directionVector(facing_));
  }
  if (!throat && passes(6)) state_.sounds.push_back(Sound::Bones);
  if (execution.frame < (throat ? throatLength : snapLength)) return false;

  score_.record(throat ? CombatAward::ThroatExecution : CombatAward::MercyKill, position_, exposureFactor(state_));
  addBloodPool(state_.effects, position_ + (throat ? 7.0F : 5.0F) * directionVector(facing_));
  enemy.position = position_;
  killEnemy(enemy, throat ? EnemySprite::BackThroat : EnemySprite::FrontSnap, 0, facing_, 0);
  reload_ = throat ? 10 : 30;
  if (execution.loot.weapon != WeaponKind::None) {
    inventory_.weapon = execution.loot.weapon;
    inventory_.ammo = execution.loot.ammo;
  }
  return true;
}

}
