#include "EnemyRules.hpp"

#include "Angles.hpp"

#include <algorithm>
#include <cmath>

// The chief of the police, the only enemy with a gun in each hand.
namespace oh {
namespace {

constexpr f32 armSpeed = 0.15F;
// The chief shoots with one hand in the first half of his animation and with the other one in the second half.
constexpr f32 chiefRest = 16;
constexpr f32 chiefRound = 15;
constexpr f32 chiefFrameSpeed = 0.25F;
constexpr i32 chiefReload = 2;

}

void stepChief(const EnemyEnvironment& world, EnemyState& chief, std::optional<glm::vec2> player, WalkRoomState& state, MissionScore& score) {
  const auto frames = [&](EnemySprite sprite) { return static_cast<f32>(world.room.enemyAssets.art(sprite).frames.size()); };
  if (chief.mode == EnemyMode::Idle) {
    chief.frame = std::fmod(chief.frame + 0.1F, frames(EnemySprite::ChiefTalk));
    return;
  }
  if (chief.mode == EnemyMode::Rise) {
    chief.frame += armSpeed;
    if (chief.frame < frames(EnemySprite::ChiefArm)) return;
    chief.mode = EnemyMode::Patrol;
    chief.frame = chiefRest;
  }
  if (!bleed(chief, state, score)) return;
  if (player && look(world, chief, *player) != Sight::Blocked) {
    chief.mode = EnemyMode::Aim;
    chief.direction = turnToward(chief.direction, directionOf(*player - chief.position), 10);
    chief.frame = chief.frame < chiefRound ? chief.frame + chiefFrameSpeed : 0;
  } else {
    chief.mode = EnemyMode::Patrol;
    chief.frame = std::min(chiefRest, chief.frame + chiefFrameSpeed);
  }
  const bool left = chief.frame >= 2 && chief.frame < 7;
  const bool right = chief.frame >= 10 && chief.frame < chiefRound;
  if (!left && !right) return;
  if (chief.attackReload > 0) {
    --chief.attackReload;
    return;
  }
  chief.attackReload = chiefReload;
  const auto muzzle = chief.position + 27.0F * directionVector(chief.direction + (left ? 20.0F : -20.0F));
  state.bullets.push_back({muzzle, muzzle, muzzle, chief.direction + randomBetween(state.random, -4, 4), 16, true});
  state.sounds.push_back(Sound::SubmachineGun);
}

}
