#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace openhotline {

WalkSession::WalkSession(const WalkRoom& room, glm::vec2 spawn, std::optional<WalkRoomState> saved,
                         PlayerInventory inventory, float facing, MissionScore score)
    : room_(&room), score_(std::move(score)), position_(spawn), camera_{spawn}, facing_(facing), inventory_(inventory) {
  if (saved) {
    state_ = std::move(*saved);
    auto enemyCount = room.enemies.size();
    if (state_.train && !room.train) throw std::runtime_error("Saved train does not match the room");
    if (state_.train && state_.train->enemiesSpawned()) {
      enemyCount += static_cast<std::size_t>(std::ranges::count(room.train->doors, true, &SubwayDoor::opens));
    }
    if (state_.alley) {
      if (!room.dumpster) throw std::runtime_error("Saved alley encounter does not match the room");
      ++enemyCount;
    }
    if (state_.doors.size() != room.doors.size() || state_.enemies.size() != enemyCount) {
      throw std::runtime_error("Saved instances do not match the room");
    }
  } else {
    for (const auto& door : room.doors) state_.doors.push_back({door.draw.rotation});
    for (const auto& enemy : room.enemies) state_.enemies.push_back(spawnEnemy(enemy, state_.random));
  }
}

float WalkSession::sweep(float distance, bool horizontal) const {
  if (distance == 0) return 0;
  const auto& mask = room_->playerMask;
  const float center = horizontal ? position_.x : position_.y;
  const float crossCenter = horizontal ? position_.y : position_.x;
  const float front = center + (horizontal ? mask.right : mask.bottom);
  const float back = center + (horizontal ? mask.left : mask.top);
  const float crossMin = crossCenter + (horizontal ? mask.top : mask.left);
  const float crossMax = crossCenter + (horizontal ? mask.bottom : mask.right);
  const float limit = static_cast<float>(horizontal ? room_->scenery.camera.width : room_->scenery.camera.height);
  distance = std::clamp(distance, -back, limit - front);

  const auto block = [&](const CollisionBox& box) {
    const float obstacleCrossMin = horizontal ? box.top : box.left;
    const float obstacleCrossMax = horizontal ? box.bottom : box.right;
    if (obstacleCrossMin >= crossMax || obstacleCrossMax <= crossMin) return;
    const float near = horizontal ? box.left : box.top;
    const float far = horizontal ? box.right : box.bottom;
    if (distance > 0 && front <= near) distance = std::min(distance, near - front);
    if (distance < 0 && back >= far) distance = std::max(distance, far - back);
  };
  for (const auto& box : room_->geometry(state_).obstacles) block(box);
  if (const auto* gate = blockedStairs()) block(*gate);
  // objHorBarrier with ylimit=1 lets the player enter the alley before the objective is complete.
  if (!horizontal && distance < 0 && !alleyCleared()) {
    for (const auto& barrier : room_->alleyExitBarriers) block(barrier);
  }
  return distance;
}

bool WalkSession::placeFree(glm::vec2 position) const {
  const auto& mask = room_->playerMask;
  const auto left = position.x + mask.left;
  const auto top = position.y + mask.top;
  const auto right = position.x + mask.right;
  const auto bottom = position.y + mask.bottom;
  if (left < 0 || top < 0 || right > static_cast<float>(room_->scenery.camera.width) ||
      bottom > static_cast<float>(room_->scenery.camera.height)) return false;
  const auto intersects = [&](const CollisionBox& box) {
    return left < box.right && right > box.left && top < box.bottom && bottom > box.top;
  };
  const auto* gate = blockedStairs();
  if (position.y < position_.y && !alleyCleared() &&
      std::ranges::any_of(room_->alleyExitBarriers, [&](const auto& barrier) {
        return position_.y + mask.top >= barrier.bottom && intersects(barrier);
      })) return false;
  return (!gate || !intersects(*gate)) && std::ranges::none_of(room_->geometry(state_).obstacles, intersects);
}

void WalkSession::moveAxis(bool horizontal, float walkSpeed) {
  auto& velocity = horizontal ? velocity_.x : velocity_.y;
  const auto otherVelocity = horizontal ? velocity_.y : velocity_.x;
  auto& coordinate = horizontal ? position_.x : position_.y;
  const auto movement = sweep(velocity, horizontal);
  if (movement == velocity) {
    coordinate += movement;
    return;
  }

  // scrPlayerMoveKeyboard tries an 8-pixel side offset at a wall or doorway before stopping.
  if (otherVelocity == 0) {
    for (const auto side : {-1.0F, 1.0F}) {
      auto target = position_;
      if (horizontal) target += glm::vec2(velocity, side * 8);
      else target += glm::vec2(side * 8, velocity);
      const auto nudge = side * walkSpeed;
      if (placeFree(target) && sweep(nudge, !horizontal) == nudge) {
        auto& crossCoordinate = horizontal ? position_.y : position_.x;
        crossCoordinate += nudge;
        return;
      }
    }
  }
  coordinate += movement;
  velocity = 0;
}

void WalkSession::step(const WalkInput& input) {
  stepWorld(input);
  score_.advanceCombo();
}

void WalkSession::stepWorld(const WalkInput& requestedInput) {
  if (car_.phase != CarPhase::Parked) {
    stepCarRide();
    return;
  }
  stepTrain();
  stepBriefcase();
  const bool depositLocked = depositingBriefcase();
  if (state_.alley && state_.alley->lidFrame() < 3) ++state_.alley->ticks;
  if (stairsOpen() || room_->dumpster) arrowPhase_ = std::fmod(arrowPhase_ + 8.0F, 360.0F);
  for (std::size_t index = 0; index < state_.doors.size(); ++index) {
    state_.doors[index].step(room_->doors[index], room_->furniture);
  }
  if (death_) {
    stepDead();
    stepEnemies(*room_, std::nullopt, state_, score_);
    updateTrain();
    return;
  }

  const bool trainLocked = state_.train && state_.train->controlsLocked();
  const bool locked = trainLocked || depositLocked;
  const WalkInput input = locked ? WalkInput{} : requestedInput;
  if (locked) {
    velocity_ = {0, 0};
    attacking_ = false;
    secondaryHold_ = 0;
  }

  constexpr float walkSpeed = 3.0F;
  constexpr float acceleration = 0.5F;
  auto direction = input.movement;
  if (glm::length(direction) > 1) direction = glm::normalize(direction);
  const auto previousPosition = position_;
  if (!executing()) {
    velocity_ += glm::clamp(direction * walkSpeed - velocity_, -acceleration, acceleration);
    moveAxis(true, walkSpeed);
    moveAxis(false, walkSpeed);
    for (std::size_t index = 0; index < state_.doors.size(); ++index) {
      state_.doors[index].contactPlayer(room_->doors[index], position_, room_->playerMask);
    }
  }
  const auto movement = position_ - previousPosition;
  const float travel = glm::length(movement);
  if (travel > 0) strideDirection_ = glm::degrees(std::atan2(-movement.y, movement.x));
  stride_ = travel > 0 ? std::fmod(stride_ + travel * 0.12F, static_cast<float>(room_->legs.size())) : 0;

  auto aim = input.look.value_or(direction);
  if (input.look) {
    const auto radians = glm::radians(camera_.angle);
    const auto c = std::cos(radians);
    const auto s = std::sin(radians);
    // Convert the cursor from viewport coordinates to a vector from the player to the world cursor.
    aim = glm::mat2(c, -s, s, c) * aim + camera_.center - position_;
  }
  if (!executing() && glm::length(aim) > 0.5F) facing_ = glm::degrees(std::atan2(-aim.y, aim.x));

  if (!locked) stepCombat(input);
  const auto hit = depositLocked || depositingBriefcase() ? std::nullopt :
                   stepEnemies(*room_, position_, state_, score_, !invulnerable_);
  updateTrain();
  if (hit && !invulnerable_) {
    die(*hit);
    return;
  }

  // Use the GMX camera's look-ahead distance and per-step easing.
  const auto facing = glm::radians(facing_);
  const auto lookAhead = input.lookFurther && input.look ? aim : 24.0F * glm::vec2(std::cos(facing), -std::sin(facing));
  const auto roomCenter = glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F;
  const auto trainFraming = glm::vec2(88, 0);
  const auto subject = trainLocked ? room_->train->draw.position : position_;
  const auto offset = subject - (trainLocked ? roomCenter - trainFraming : roomCenter);
  // objPlayerMouseHouse pans to the visible train, with an 88-pixel horizontal framing offset.
  const auto target = trainLocked ? subject - offset * 0.2F + trainFraming : position_ + lookAhead;
  // objDumpster centers the deposit pose with a slight bias towards the room center.
  if (depositLocked || depositingBriefcase()) camera_.center = position_ - offset * 0.2F;
  else camera_.center = glm::mix(camera_.center, target, 0.1F);
  camera_.angle = glm::length(offset) * std::sin(2 * std::atan2(offset.y, offset.x)) / 160;
  stepParkedCar();
}

void WalkSession::die(const EnemyHit& hit) {
  // scrPlayerDieMelee uses a cut frame for knives, or a front/back blunt frame for other melee weapons.
  const bool cut = hit.weapon == WeaponKind::Knife;
  const auto sprite = cut ? std::size_t{2} :
      (std::uniform_int_distribution<int>(0, 2)(state_.random) == 2 ? std::size_t{1} : std::size_t{0});
  const auto frame = cut ? std::uniform_int_distribution<int>(2, 4)(state_.random)
                         : std::uniform_int_distribution<int>(4, 14)(state_.random);
  const auto delta = position_ - hit.attacker;
  const auto direction = glm::degrees(std::atan2(-delta.y, delta.x));
  death_ = Death{sprite, static_cast<std::size_t>(frame) % room_->deathFrames[sprite].size(),
                 direction, std::uniform_real_distribution<float>(1.5F, 2.5F)(state_.random),
                 std::uniform_int_distribution<int>(0, 1)(state_.random) == 0 ? -1.0F : 1.0F};
  if (execution_) {
    state_.enemies[execution_->target].executing = false;
    execution_.reset();
  }
  if (inventory_.weapon != WeaponKind::None) {
    // scrPlayerDieMelee releases the held weapon at the player, in the direction of the hit.
    const auto dropDirection = direction + std::uniform_real_distribution<float>(-25, 25)(state_.random);
    const auto dropSpeed = std::uniform_real_distribution<float>(2, 3)(state_.random);
    state_.weapons.push_back(spawnWeaponDrop(inventory_.weapon, position_, dropDirection, dropSpeed,
                                             inventory_.ammo, state_.random));
    inventory_ = {};
  }
  attacking_ = false;
  velocity_ = {0, 0};
}

void WalkSession::stepDead() {
  // objPlayerDead comes to rest with friction 0.1. The camera stops tracking the destroyed player.
  auto& corpse = *death_;
  if (corpse.speed == 0) return;
  const auto angle = glm::radians(corpse.direction);
  const auto delta = corpse.speed * glm::vec2(std::cos(angle), -std::sin(angle));
  if (placeFree(position_ + delta)) {
    position_ += delta;
    corpse.speed = std::max(0.0F, corpse.speed - 0.1F);
  } else {
    corpse.speed = 0;
  }
}

std::size_t WalkSession::remainingEnemies() const {
  // objTransitioner counts idle and knocked-out enemies, including objESubwayStatic.
  return static_cast<std::size_t>(std::ranges::count_if(state_.enemies, [](const EnemyState& enemy) {
    return enemy.active && !enemy.corpse;
  }));
}

bool WalkSession::stairsOpen() const {
  return room_->stairs && !state_.train && remainingEnemies() == 0;
}

const CollisionBox* WalkSession::blockedStairs() const {
  return room_->stairs && !stairsOpen() ? &room_->stairs->trigger : nullptr;
}

bool WalkSession::stairsContact() const {
  return !dead() && !executing() && stairsOpen() &&
         overlaps(collisionShape(room_->playerMask, position_), room_->stairs->trigger);
}

void WalkSession::stepStairs() {
  // The persistent GMX player walks along addy * 3 while the room fades out.
  velocity_ = room_->stairs->direction * 3.0F;
  step({room_->stairs->direction});
}

void WalkSession::appendRoomDraws(std::vector<SpriteDraw>& draws, bool leaving) const {
  appendBriefcaseDraws(draws);
  appendTrainDraws(draws);
  appendCarDraws(draws);
  appendDumpsterDraws(draws);
  if (!dead() && !leaving && stairsOpen()) {
    auto arrow = room_->stairs->arrow;
    arrow.position.y -= 3.0F * std::sin(glm::radians(arrowPhase_));
    draws.push_back(std::move(arrow));
  }
}

void WalkSession::appendEnemyDraws(std::vector<SpriteDraw>& draws) const {
  const auto appendWithShadow = [&](SpriteDraw pose) {
    auto shadow = pose;
    shadow.position += glm::vec2(1, 1);
    shadow.color = 0x80000000;
    draws.push_back(std::move(shadow));
    draws.push_back(std::move(pose));
  };
  const auto& assets = room_->enemyAssets;
  for (const auto& enemy : state_.enemies) {
    if (!enemy.active || enemy.executing) continue;
    const auto& art = assets.art(enemy.sprite());
    if (art.legs) {
      const auto& legFrames = enemy.kind == EnemyKind::Briefcase ? room_->legs :
                              enemy.kind == EnemyKind::Hobo ? assets.hoboLegs : assets.legs;
      const auto index = static_cast<std::size_t>(enemy.frame * 2) % legFrames.size();
      auto legs = legFrames[index];
      legs.position = enemy.position;
      legs.rotation = enemy.direction;
      legs.scale.y = enemy.scaleY;
      legs.depth = art.frames.front().depth;
      appendWithShadow(std::move(legs));
    }
    auto body = art.frames[static_cast<std::size_t>(enemy.frame) % art.frames.size()];
    body.position = enemy.position;
    body.rotation = enemy.direction;
    body.scale.y = enemy.scaleY;
    appendWithShadow(std::move(body));
    if (enemy.kind == EnemyKind::Hobo && enemy.knockedOut) {
      auto arrow = room_->dumpster->arrow;
      arrow.position = enemy.position - glm::vec2(0, 8 - 3 * std::cos(glm::radians(arrowPhase_)));
      arrow.depth = art.frames.front().depth;
      draws.push_back(std::move(arrow));
    }
  }
  for (const auto& weapon : state_.weapons) {
    auto pose = assets.weapons[static_cast<std::size_t>(weapon.kind)];
    pose.position = weapon.position;
    pose.rotation = weapon.angle;
    pose.scale.y = weapon.scaleY;
    if (weapon.speed == 0) pose.depth = 1;
    appendWithShadow(std::move(pose));
  }
  if (death_) {
    auto pose = room_->deathFrames[death_->sprite][death_->frame];
    pose.position = position_;
    pose.rotation = death_->direction;
    pose.scale.y = death_->scaleY;
    appendWithShadow(std::move(pose));
  }
}

WalkSession makeDoorTrial(const WalkRoom& room, std::size_t doorIndex, DoorTrial trial) {
  const auto& door = room.doors.at(doorIndex);
  if (door.solid || room.enemies.empty()) throw std::runtime_error("The door trial needs an unlocked door and an enemy");
  const auto along = door.horizontal ? glm::vec2(1, 0) : glm::vec2(0, 1);
  const auto playerSide = door.horizontal ? glm::vec2(0, 1) : glm::vec2(-1, 0);
  const auto center = door.draw.position + along * 16.0F;
  const auto enemyPosition = center - playerSide * 18.0F;
  const auto playerPosition = center + playerSide * (trial == DoorTrial::EnemyPush ? 48.0F : 26.0F);
  WalkSession initial(room, playerPosition);
  auto state = initial.state();
  const auto nearest = std::ranges::min_element(state.enemies, {}, [&](const EnemyState& enemy) {
    return glm::distance(enemy.position, center);
  });
  for (auto& enemy : state.enemies) enemy.active = false;
  const auto kind = trial == DoorTrial::EnemyPush ? EnemyKind::Mobile : EnemyKind::Stationary;
  const auto direction = door.horizontal ? 270.0F : 180.0F;
  *nearest = spawnEnemy({kind, enemyPosition, direction}, state.random);
  nearest->weapon = WeaponKind::Club;
  nearest->checkDelay = 30;
  return WalkSession(room, playerPosition, std::move(state));
}

WalkSession makeAiTrial(const WalkRoom& room, AiTrial trial) {
  const bool downstairs = room.title == "The Metro — Downstairs";
  const bool entrance = room.title == "The Metro — Station entrance";
  const bool available = (entrance && trial != AiTrial::LostTarget) ||
                         (downstairs && (trial == AiTrial::WallChase || trial == AiTrial::LostTarget));
  if (room.enemies.empty() || !available) {
    throw std::runtime_error("The AI trial is unavailable in this room");
  }
  glm::vec2 enemyPosition{320, 260};
  glm::vec2 playerPosition{320, 295};
  glm::vec2 post = enemyPosition;
  if (trial == AiTrial::WallChase) {
    enemyPosition = downstairs ? glm::vec2(384, 224) : glm::vec2(232, 152);
    playerPosition = downstairs ? glm::vec2(384, 304) : glm::vec2(240, 240);
    post = enemyPosition;
  } else if (trial == AiTrial::ReturnToPost) {
    playerPosition = {320, 230};
    post = {320, 310};
  } else if (trial == AiTrial::LostTarget) {
    enemyPosition = {460, 144};
    playerPosition = {510, 144};
    post = {448, 112};
  }
  WalkSession initial(room, playerPosition);
  auto state = initial.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  auto& enemy = downstairs ? *std::ranges::min_element(state.enemies, {}, [&](const EnemyState& candidate) {
    return glm::distance(candidate.position, enemyPosition);
  }) : state.enemies.front();
  const auto delta = playerPosition - enemyPosition;
  const auto direction = glm::degrees(std::atan2(-delta.y, delta.x));
  enemy = spawnEnemy({EnemyKind::Stationary, enemyPosition, direction}, state.random);
  enemy.spawn = post;
  enemy.weapon = WeaponKind::Club;
  enemy.mode = EnemyMode::Charge;
  enemy.frame = 0;
  return WalkSession(room, playerPosition, std::move(state));
}

}
