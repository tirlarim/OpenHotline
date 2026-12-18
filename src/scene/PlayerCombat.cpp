#include "WalkSession.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {
namespace {

glm::vec2 directionVector(float direction) {
  const auto angle = glm::radians(direction);
  return {std::cos(angle), -std::sin(angle)};
}

struct AttackTiming {
  int firstFrame;
  float frameSpeed;
  int reload;
};

// scrPlayerShoot: punch, club, pipe, bat, knife.
constexpr AttackTiming bagTiming{1, 0.5F, 20};
constexpr std::array<AttackTiming, 5> attackTimings{{
    {0, 0.5F, 20}, {1, 0.7F, 19}, {1, 0.7F, 22}, {1, 0.7F, 25}, {0, 1, 10}
}};

}

void WalkSession::stepCombat(const WalkInput& input) {
  if (execution_) {
    stepExecution(input.attackPressed);
    return;
  }
  if (reload_ > 0) --reload_;
  if ((input.attackHeld || input.attackPressed) && tryDepositBriefcase()) return;
  if (input.secondaryPressed) pickUpBriefcase();
  if (!inventory_.briefcase) {
    constexpr int dropHoldSteps = 20;
    if (input.secondaryReleased) {
      if (secondaryHold_ < dropHoldSteps && reload_ == 0) changeWeapon(false);
      secondaryHold_ = 0;
    } else if (input.secondaryHeld) {
      if (secondaryHold_ < dropHoldSteps) ++secondaryHold_;
      if (secondaryHold_ == dropHoldSteps && reload_ == 0) {
        changeWeapon(true);
        ++secondaryHold_; // Suppress a second interaction until the button is released.
      }
    } else {
      secondaryHold_ = 0;
    }
  }
  if (input.executePressed) {
    startExecution();
    if (execution_) return;
  }

  const auto slot = weaponSlot(inventory_.weapon);
  const auto& timing = inventory_.briefcase ? bagTiming : attackTimings[slot];
  const auto& frames = inventory_.briefcase ? room_->bagAttack : room_->attacks[slot];
  if (attacking_) {
    attackFrame_ += timing.frameSpeed;
    if (attackFrame_ >= static_cast<float>(frames.size())) {
      attacking_ = false;
      scaleY_ = -scaleY_;
    }
  }
  if ((input.attackHeld || input.attackPressed) && reload_ == 0) {
    attacking_ = true;
    attackFrame_ = static_cast<float>(timing.firstFrame);
    reload_ = timing.reload;
  }
  // The source tests the two forward contact probes while the attack sprite is active.
  if (attacking_) {
    playerMelee(*room_, position_, facing_, inventory_, state_, score_);
  }
}

void WalkSession::changeWeapon(bool drop) {
  auto next = PlayerInventory{};
  // objWeapon is created only after a moving objWeaponThrow settles.
  const auto pickup = std::ranges::find_if(state_.weapons, [&](const WeaponDrop& weapon) {
    return weapon.speed == 0 && glm::distance(position_, weapon.position) < 32;
  });
  if (pickup != state_.weapons.end()) {
    next = {pickup->kind, pickup->ammo};
    score_.pickUp(pickup->kind);
    state_.weapons.erase(pickup);
  }

  if (inventory_.weapon != WeaponKind::None) {
    const float angle = facing_ + (drop ? 90 : 0);
    auto position = position_;
    const auto delta = directionVector(angle);
    // Advance to the throw origin, stopping at the first solid mask or door.
    for (int pixel = 0; pixel < (drop ? 8 : 12); ++pixel) {
      const auto target = position + delta;
      if (!combatLineClear(*room_, state_, position, target)) break;
      position = target;
    }
    const auto direction = angle + std::uniform_real_distribution<float>(drop ? -20 : -5, drop ? 20 : 5)(state_.random);
    const auto speed = drop ? std::uniform_real_distribution<float>(1, 3)(state_.random) : 8.0F;
    state_.weapons.push_back(spawnWeaponDrop(inventory_.weapon, position, direction, speed, inventory_.ammo, state_.random));
  }
  inventory_ = next;
  attacking_ = false;
}

void WalkSession::startExecution() {
  const auto playerShape = collisionShape(room_->playerMask, position_);
  for (std::size_t index = 0; index < state_.enemies.size(); ++index) {
    auto& enemy = state_.enemies[index];
    if (!enemy.active || !enemy.knockedOut || enemy.executing) continue;
    const bool hobo = enemy.kind == EnemyKind::Hobo;
    if (hobo ? !(inventory_.unarmed() || inventory_.weapon == WeaponKind::Bat) : reload_ > 0) continue;
    const auto shape = collisionShape(room_->enemyAssets.art(enemy.sprite()).mask,
                                      enemy.position, enemy.direction, glm::vec2(hobo ? 2 : 3));
    if (!overlaps(playerShape, shape) || !combatLineClear(*room_, state_, position_, enemy.position)) continue;
    // The execution object takes the knocked-out instance's position and angle.
    auto previous = position_;
    position_ = enemy.position;
    facing_ = enemy.direction;
    velocity_ = {0, 0};
    attacking_ = false;
    secondaryHold_ = 0;
    enemy.executing = true;
    const bool punch = inventory_.unarmed();
    execution_ = Execution{index, punch ? 3.0F : 0.0F, 0, 0,
                           punch ? std::uniform_int_distribution<int>(1, 4)(state_.random) : 0, previous};
    return;
  }
}

void WalkSession::stepExecution(bool attackPressed) {
  auto& execution = *execution_;
  bool finished = false;
  if (inventory_.unarmed()) {
    // objEnemyBash waits at frame 3 for each new left mouse press.
    if (execution.frame < 3) execution.frame = std::min(3.0F, execution.frame + 0.25F);
    else if (attackPressed) {
      if (execution.punches == 0) finished = true;
      else {
        --execution.punches;
        execution.frame = 0;
      }
    }
  } else if (inventory_.weapon == WeaponKind::Knife) {
    execution.frame += 0.15F;
    finished = execution.frame >= 7;
  } else {
    // objPHoboBlunt needs one swing. objPBluntKill uses three.
    const int lastHurt = state_.enemies[execution.target].kind == EnemyKind::Hobo ? 4 : 11;
    if (execution.frame == 0 && execution.hurt == static_cast<float>(execution.targetHurt) && attackPressed) {
      execution.targetHurt = std::min(lastHurt, execution.targetHurt + 4);
      execution.hurt += 1;
      execution.frame = 7;
    }
    execution.hurt = std::min(static_cast<float>(execution.targetHurt), execution.hurt + 0.25F);
    execution.frame = std::max(0.0F, execution.frame - 0.5F);
    finished = execution.hurt == static_cast<float>(lastHurt) && execution.frame == 0;
  }
  if (!finished) return;

  finishEnemy(state_.enemies[execution.target], inventory_, state_, score_);
  reload_ = inventory_.unarmed() || inventory_.weapon == WeaponKind::Knife ? 30 : 10;
  // Restore a legal standing position if the execution was next to a wall.
  if (!placeFree(position_)) {
    const auto away = -directionVector(facing_);
    for (int pixel = 1; pixel <= 16; ++pixel) {
      const auto target = position_ + away * static_cast<float>(pixel);
      if (placeFree(target)) {
        position_ = target;
        break;
      }
    }
    if (!placeFree(position_)) position_ = execution.previousPosition;
  }
  execution_.reset();
}

void WalkSession::appendPlayerDraws(std::vector<SpriteDraw>& draws) const {
  if (dead() || car_.phase == CarPhase::Departing) return;
  const auto slot = weaponSlot(inventory_.weapon);
  const auto append = [&](SpriteDraw pose, float direction, float scaleY) {
    pose.position = position_;
    pose.rotation = direction;
    pose.scale.y = scaleY;
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  if (depositingBriefcase()) {
    const auto frame = static_cast<std::size_t>(1 + state_.alley->ticks / 2);
    append(room_->dumpster->depositFrames[frame], facing_, 1);
    return;
  }
  if (execution_) {
    const bool hobo = state_.enemies[execution_->target].kind == EnemyKind::Hobo;
    const auto& executionFrames = hobo && inventory_.unarmed() ? room_->enemyAssets.hoboBash :
                                  inventory_.briefcase ? room_->bagExecution : room_->executions[slot];
    if (!inventory_.unarmed() && inventory_.weapon != WeaponKind::Knife) {
      const auto& frames = room_->enemyAssets.art(hobo ? EnemySprite::HoboGround : EnemySprite::BluntKill).frames;
      auto bottom = frames[std::min(static_cast<std::size_t>(execution_->hurt), frames.size() - 1)];
      bottom.depth = executionFrames.front().depth;
      append(std::move(bottom), facing_, 1);
    }
    append(executionFrames[static_cast<std::size_t>(execution_->frame)], facing_, 1);
    return;
  }
  append(room_->legs[static_cast<std::size_t>(stride_)], strideDirection_, 1);
  const auto& attacks = inventory_.briefcase ? room_->bagAttack : room_->attacks[slot];
  const auto& walks = car_.phase == CarPhase::Boarding ? room_->body :
                      inventory_.briefcase ? room_->bagWalk :
                      slot == 0 ? room_->body : room_->armedWalks[slot];
  const auto& frames = attacking_ ? attacks : walks;
  const auto frame = attacking_ ? static_cast<std::size_t>(attackFrame_) : static_cast<std::size_t>(stride_ * 0.5F);
  append(frames[frame % frames.size()], facing_, scaleY_);
}

WalkSession makeCombatTrial(const WalkRoom& room, CombatTrial trial, WeaponKind weapon) {
  if (room.title != "The Metro — Station entrance") throw std::runtime_error("Combat trials require the station entrance");
  const glm::vec2 player{300, 280};
  WalkSession initial(room, player);
  auto state = initial.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  PlayerInventory inventory{weapon, 0};
  if (trial == CombatTrial::Pickup) {
    state.weapons.push_back({weapon == WeaponKind::None ? WeaponKind::Bat : weapon, player + glm::vec2(20, 0),
                             0, 0, 0, 1, 1, 24});
    inventory = {};
  } else {
    const auto distance = trial == CombatTrial::Throw ? 76.0F : 24.0F;
    auto& enemy = state.enemies.front();
    enemy = spawnEnemy({EnemyKind::Stationary, player + glm::vec2(distance, 0), 0}, state.random);
    enemy.weapon = WeaponKind::Club;
    enemy.checkDelay = 600;
    if (trial == CombatTrial::Execution) {
      enemy.knockedOut = true;
      enemy.weapon = WeaponKind::None;
      enemy.recovery = 600;
      enemy.frame = 1;
    }
  }
  if (trial == CombatTrial::Throw && weapon == WeaponKind::None) inventory.weapon = WeaponKind::Bat;
  return WalkSession(room, player, std::move(state), inventory);
}

}
