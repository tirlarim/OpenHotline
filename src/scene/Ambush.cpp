#include "PlayerCombat.hpp"

#include "Angles.hpp"
#include "PlayerMovement.hpp"
#include "Results.hpp"

#include <algorithm>

// Killing somebody who does not lie knocked out: an enemy on his feet and one who crawls away.
namespace oh {
namespace {

constexpr f32 ambushSpeed = 0.25F;
constexpr f32 throatLength = 10.25F;
constexpr f32 snapLength = 12;

void beginAmbush(Player& player, WalkRoomState& state, usize target, Player::ExecutionStyle style, glm::vec2 place, f32 facing) {
  auto& enemy = state.enemies[target];
  const auto previous = player.position;
  player.position = place;
  player.facing = facing;
  player.velocity = {0, 0};
  player.attacking = false;
  player.secondaryHold = 0;
  enemy.executing = true;
  player.execution = Player::Execution{.target = target, .frame = style == Player::ExecutionStyle::Snap ? 1.0F : 0.0F, .previousPosition = previous, .style = style};
}

}

void letGoOfWeapon(Player& player, WalkRoomState& state, f32 side) {
  if (player.inventory.weapon == WeaponKind::None) return;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(state.random); };
  const auto direction = player.facing + side * between(70, 110);
  const auto speed = between(1, 3);
  state.weapons.push_back(spawnWeaponDrop(player.inventory.weapon, player.position + 8.0F * directionVector(player.facing + side * 90), direction, speed,
                                           player.inventory.ammo, state.random));
  state.weapons.back().used = true;
  player.inventory.weapon = WeaponKind::None;
  player.inventory.ammo = 0;
}

bool cutThroatOfEnemy(Player& player, const PlayerWorld& world) {
  if (player.inventory.briefcase || player.reload > 0) return false;
  const auto ahead = directionVector(player.facing);
  const auto reach = collisionShape(world.room.playerMask, player.position + 12.0F * ahead);
  for (usize index = 0; index < world.state.enemies.size(); ++index) {
    auto& enemy = world.state.enemies[index];
    if (!combatTarget(enemy) || enemy.kind == EnemyKind::Dog || enemy.kind == EnemyKind::Brute || enemy.kind == EnemyKind::Chief || enemy.police) continue;
    const auto body = collisionShape(world.room.enemyAssets.art(enemy.sprite()).mask, enemy.position, enemy.direction, {1, enemy.scaleY});
    if (!overlaps(reach, body) || !combatLineClear(world.room, world.state, player.position, enemy.position)) continue;
    // The source loses a rifle here, because its number is zero.
    const auto loot = seizeEnemy(enemy, world.state, player.masked && player.mask == willemMask);
    letGoOfWeapon(player, world.state, 1);
    beginAmbush(player, world.state, index, Player::ExecutionStyle::Throat, player.position + 7.0F * ahead, player.facing);
    player.execution->loot = loot;
    shakeCamera(world.state.effects, 4);
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Throw, Sound::WallHit});
    return true;
  }
  return false;
}

bool snapNeckOfCrawler(Player& player, const PlayerWorld& world) {
  for (usize index = 0; index < world.state.enemies.size(); ++index) {
    const auto& enemy = world.state.enemies[index];
    if (!enemy.active || enemy.executing || enemy.corpse != EnemySprite::Crawl || glm::distance(player.position, enemy.position) >= 12) continue;
    letGoOfWeapon(player, world.state, -1);
    beginAmbush(player, world.state, index, Player::ExecutionStyle::Snap, enemy.position, enemy.direction);
    return true;
  }
  return false;
}

bool stepAmbush(Player& player, const PlayerWorld& world) {
  auto& execution = *player.execution;
  auto& enemy = world.state.enemies[execution.target];
  const auto before = execution.frame;
  execution.frame += ambushSpeed;
  const auto passes = [&](f32 frame) { return before < frame && execution.frame >= frame; };
  const bool throat = execution.style == Player::ExecutionStyle::Throat;
  if (throat && passes(4)) {
    world.state.sounds.push_back(Sound::Hit);
    burstOfBlood(world.state.effects, player.position + 8.0F * directionVector(player.facing));
  }
  if (!throat && passes(6)) world.state.sounds.push_back(Sound::Bones);
  if (execution.frame < (throat ? throatLength : snapLength)) return false;

  world.score.record(throat ? CombatAward::ThroatExecution : CombatAward::MercyKill, player.position, exposureFactor(world.state));
  addBloodPool(world.state.effects, player.position + (throat ? 7.0F : 5.0F) * directionVector(player.facing));
  enemy.position = player.position;
  killEnemy(enemy, throat ? EnemySprite::BackThroat : EnemySprite::FrontSnap, 0, player.facing, 0);
  player.reload = throat ? 10 : 30;
  if (execution.loot.weapon != WeaponKind::None) {
    player.inventory.weapon = execution.loot.weapon;
    player.inventory.ammo = execution.loot.ammo;
  }
  return true;
}

}
