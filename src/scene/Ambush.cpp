#include "WalkSession.hpp"

#include "Angles.hpp"

#include <algorithm>

// Killing somebody who does not lie knocked out: an enemy on his feet and one who crawls away.
namespace oh {
namespace {

constexpr f32 ambushSpeed = 0.25F;
constexpr f32 throatLength = 10.25F;
constexpr f32 snapLength = 12;

}

void WalkSession::letGoOfWeapon(f32 side) {
  if (player_.inventory.weapon == WeaponKind::None) return;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(state_.random); };
  const auto direction = player_.facing + side * between(70, 110);
  const auto speed = between(1, 3);
  state_.weapons.push_back(spawnWeaponDrop(player_.inventory.weapon, player_.position + 8.0F * directionVector(player_.facing + side * 90), direction, speed,
                                           player_.inventory.ammo, state_.random));
  state_.weapons.back().used = true;
  player_.inventory.weapon = WeaponKind::None;
  player_.inventory.ammo = 0;
}

void WalkSession::beginAmbush(usize target, Player::ExecutionStyle style, glm::vec2 place, f32 facing) {
  auto& enemy = state_.enemies[target];
  const auto previous = player_.position;
  player_.position = place;
  player_.facing = facing;
  player_.velocity = {0, 0};
  player_.attacking = false;
  player_.secondaryHold = 0;
  enemy.executing = true;
  player_.execution = Player::Execution{.target = target, .frame = style == Player::ExecutionStyle::Snap ? 1.0F : 0.0F, .previousPosition = previous, .style = style};
}

bool WalkSession::cutThroatOfEnemy() {
  if (player_.inventory.briefcase || player_.reload > 0) return false;
  const auto ahead = directionVector(player_.facing);
  const auto reach = collisionShape(room_->playerMask, player_.position + 12.0F * ahead);
  for (usize index = 0; index < state_.enemies.size(); ++index) {
    auto& enemy = state_.enemies[index];
    if (!combatTarget(enemy) || enemy.kind == EnemyKind::Dog || enemy.kind == EnemyKind::Brute || enemy.kind == EnemyKind::Chief || enemy.police) continue;
    const auto body = collisionShape(room_->enemyAssets.art(enemy.sprite()).mask, enemy.position, enemy.direction, {1, enemy.scaleY});
    if (!overlaps(reach, body) || !combatLineClear(*room_, state_, player_.position, enemy.position)) continue;
    // The source loses a rifle here, because its number is zero.
    const auto loot = seizeEnemy(enemy, state_, player_.masked && player_.mask == willemMask);
    letGoOfWeapon(1);
    beginAmbush(index, Player::ExecutionStyle::Throat, player_.position + 7.0F * ahead, player_.facing);
    player_.execution->loot = loot;
    shakeCamera(state_.effects, 4);
    state_.sounds.insert(state_.sounds.end(), {Sound::Throw, Sound::WallHit});
    return true;
  }
  return false;
}

bool WalkSession::snapNeckOfCrawler() {
  for (usize index = 0; index < state_.enemies.size(); ++index) {
    const auto& enemy = state_.enemies[index];
    if (!enemy.active || enemy.executing || enemy.corpse != EnemySprite::Crawl || glm::distance(player_.position, enemy.position) >= 12) continue;
    letGoOfWeapon(-1);
    beginAmbush(index, Player::ExecutionStyle::Snap, enemy.position, enemy.direction);
    return true;
  }
  return false;
}

bool WalkSession::stepAmbush() {
  auto& execution = *player_.execution;
  auto& enemy = state_.enemies[execution.target];
  const auto before = execution.frame;
  execution.frame += ambushSpeed;
  const auto passes = [&](f32 frame) { return before < frame && execution.frame >= frame; };
  const bool throat = execution.style == Player::ExecutionStyle::Throat;
  if (throat && passes(4)) {
    state_.sounds.push_back(Sound::Hit);
    burstOfBlood(state_.effects, player_.position + 8.0F * directionVector(player_.facing));
  }
  if (!throat && passes(6)) state_.sounds.push_back(Sound::Bones);
  if (execution.frame < (throat ? throatLength : snapLength)) return false;

  score_.record(throat ? CombatAward::ThroatExecution : CombatAward::MercyKill, player_.position, exposureFactor(state_));
  addBloodPool(state_.effects, player_.position + (throat ? 7.0F : 5.0F) * directionVector(player_.facing));
  enemy.position = player_.position;
  killEnemy(enemy, throat ? EnemySprite::BackThroat : EnemySprite::FrontSnap, 0, player_.facing, 0);
  player_.reload = throat ? 10 : 30;
  if (execution.loot.weapon != WeaponKind::None) {
    player_.inventory.weapon = execution.loot.weapon;
    player_.inventory.ammo = execution.loot.ammo;
  }
  return true;
}

}
