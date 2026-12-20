#include "Producer.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr f32 strikeDistance = 16;
constexpr f32 finishDistance = 12;
constexpr f32 chargeSpeed = 3;
constexpr f32 pathSpeed = 2.5F;

// The player stands near the front door, where the girl can see him leave.
bool leaves(glm::vec2 player) { return player.x < 128 && player.y > 456; }

// Nothing stands between the two, not even furniture.
bool openWay(const EnemyEnvironment& world, glm::vec2 from, glm::vec2 to) {
  const auto delta = to - from;
  const auto samples = static_cast<i32>(std::round(glm::length(delta) / 4));
  for (i32 index = 1; index <= samples; ++index) {
    const auto place = from + delta * (static_cast<f32>(index) / static_cast<f32>(samples));
    if (!freePosition(world, collisionShape(world.room.enemyAssets.weaponMask, place))) return false;
  }
  return true;
}

}

void WalkSession::meetProducer() {
  if (!room_->producer || state_.producer) return;
  // objBoss1Spawn puts him in front of his chair.
  const auto seat = room_->producer->idle.position + glm::vec2(8, 16);
  state_.producer.emplace(seat, seat);
  // The gate opens, and the front door closes.
  for (usize index = 0; index < state_.doors.size(); ++index) {
    auto& door = state_.doors[index];
    if (room_->doors[index].draw.position.x >= 80) continue;
    door = {};
    door.barred = true;
  }
  room_->updateGeometry(state_);
}

void WalkSession::producerHolds(SceneHold& hold) const {
  if (!state_.producer) return;
  hold.storyHud = hold.lit = true;
  if (finishesProducer()) hold.locked = hold.pinned = hold.turned = hold.keepsFacing = true;
  if (carriesGirl()) hold.slowTo(1.5F);
}

bool WalkSession::finishesProducer() const {
  return state_.producer && state_.producer->phase == ProducerPhase::Finish;
}

void WalkSession::finishProducer() {
  auto& producer = *state_.producer;
  if (player_.inventory.weapon != WeaponKind::None) letGoOfWeapon(player_, state_, 1);
  producer.phase = ProducerPhase::Finish;
  producer.frame = 0;
  player_.position = producer.position;
  player_.facing = producer.direction;
  player_.velocity = {0, 0};
  player_.attacking = false;
  player_.secondaryHold = 0;
  player_.wounds = 0;
}

std::optional<EnemyHit> WalkSession::stepProducer() {
  if (!state_.producer) return std::nullopt;
  auto& producer = *state_.producer;
  auto& random = state_.random;
  producer.previous = producer.position;
  const auto bullets = std::exchange(producer.bullets, 0);
  const auto push = std::exchange(producer.push, {0, 0});
  if (producer.standing() && bullets > 1) {
    producer.weak = producer.strength <= 1;
    producer.beaten = producer.strength <= 0;
    --producer.strength;
    producer.phase = ProducerPhase::Down;
    producer.direction = directionOf(push);
    producer.speed = 1;
    producer.wait = producer.beaten ? 90 : 60;
    producer.frame = producer.weak ? 1 : 0;
    producer.path.clear();
    return std::nullopt;
  }
  if (producer.standing() && bullets == 1 && producer.taunts == 0) {
    producer.phase = ProducerPhase::Taunt;
    producer.frame = 0;
    producer.taunts = 1;
  }

  const auto distance = glm::distance(producer.position, player_.position);
  switch (producer.phase) {
    case ProducerPhase::Arrival:
      if (--producer.wait > 0) break;
      talk_.sayAsBoss(player_, BossTalk::ProducerGreets, {texts().speeches->producer_greets, Face::Producer});
      producer.phase = ProducerPhase::Greeting;
      break;
    case ProducerPhase::Greeting:
      if (talking()) break;
      producer.phase = ProducerPhase::Fight;
      producer.wait = 30;
      break;
    case ProducerPhase::Taunt:
      producer.frame += 0.15F;
      if (producer.frame >= 4) producer.phase = ProducerPhase::Fight;
      break;
    case ProducerPhase::Attack:
      producer.frame += 0.25F;
      if (producer.frame >= static_cast<f32>(room_->producer->attack.size())) {
        producer.phase = ProducerPhase::Fight;
        producer.frame = 0;
      }
      if (!dead() && distance < strikeDistance) return EnemyHit{WeaponKind::Club, producer.position};
      break;
    case ProducerPhase::Fight: {
      if (dead()) break;
      if (distance < strikeDistance) {
        // He catches every weapon that the player swings at him.
        if (!player_.attacking || player_.inventory.unarmed() || isGun(player_.inventory.weapon)) {
          producer.phase = ProducerPhase::Attack;
          producer.frame = 0;
          return EnemyHit{WeaponKind::Club, producer.position};
        }
        state_.sounds.push_back(Sound::Parry);
        letGoOfWeapon(player_, state_, 1);
        player_.attacking = false;
        if (producer.taunts < 2) {
          producer.phase = ProducerPhase::Taunt;
          producer.frame = 0;
          producer.taunts = 2;
          break;
        }
      }
      const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
      const auto follow = [&] {
        while (producer.waypoint < producer.path.size()) {
          const auto way = producer.path[producer.waypoint] - producer.position;
          const auto length = glm::length(way);
          if (length < 0.05F) {
            ++producer.waypoint;
            continue;
          }
          producer.direction = directionOf(way);
          producer.position += way / length * std::min(pathSpeed, length);
          producer.frame += 0.3F;
          return;
        }
      };
      if (producer.wait > 0) {
        --producer.wait;
        follow();
      } else if (openWay(world, producer.position, player_.position)) {
        producer.path.clear();
        producer.direction = directionOf(player_.position - producer.position);
        producer.position += std::min(chargeSpeed, distance) * directionVector(producer.direction);
        producer.frame += 0.3F;
      } else {
        producer.wait = 20;
        const auto goal = player_.position + glm::vec2(randomBetween(random, -32, 32), randomBetween(random, -32, 32));
        producer.path = world.geometry.navigation.path(producer.position, goal);
        producer.waypoint = 0;
        follow();
      }
      break;
    }
    case ProducerPhase::Down: {
      const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
      const auto next = producer.position + producer.speed * directionVector(producer.direction);
      if (freePosition(world, collisionShape(room_->producer->mask, next))) producer.position = next;
      else producer.speed = 0;
      producer.speed = std::max(0.0F, producer.speed - 0.1F);
      if (producer.wait > 0) --producer.wait;
      if (!dead() && producer.weak && distance < finishDistance) {
        finishProducer();
      } else if (producer.speed == 0 && producer.wait == 0) {
        producer.phase = producer.beaten ? ProducerPhase::Beg : ProducerPhase::Rise;
        producer.frame = 0;
        if (producer.beaten && !dead()) talk_.sayAsBoss(player_, BossTalk::ProducerPleads, {texts().speeches->producer_pleads, Face::ProducerHurt});
      }
      break;
    }
    case ProducerPhase::Rise:
      producer.frame += 0.2F;
      if (producer.frame < 5) break;
      producer.phase = ProducerPhase::Fight;
      producer.frame = 0;
      producer.wait = 30;
      producer.taunts = 0;
      break;
    case ProducerPhase::Beg:
      producer.frame = producer.frame < 7.3F ? producer.frame + 0.125F : 4;
      if (!talking() && !dead() && distance < finishDistance) finishProducer();
      break;
    case ProducerPhase::Finish: {
      const auto before = producer.frame;
      const auto face = producer.position + 24.0F * directionVector(producer.direction);
      producer.frame += 0.15F;
      if (before <= 13 && producer.frame > 13) {
        state_.sounds.push_back(Sound::Hit);
        pierceBody(state_.effects, face, 2);
      }
      if (producer.frame < 29) break;
      addBloodPool(state_.effects, face);
      producer.phase = ProducerPhase::Dead;
      player_.reload = 20;
      for (i32 pixel = 0; pixel < 16 && !placeFree(player_, ground(), player_.position); ++pixel) player_.position -= directionVector(player_.facing);
      break;
    }
    case ProducerPhase::Dead: stepGirl(); break;
  }
  return std::nullopt;
}

void WalkSession::stepGirl() {
  auto& producer = *state_.producer;
  switch (producer.girl) {
    case GirlPhase::Waiting:
      if (producer.girlWait > 0) {
        --producer.girlWait;
      } else if (leaves(player_.position) || glm::distance(player_.position, room_->producer->girl.front().position) < 64) {
        talk_.say(player_, {leaves(player_.position) ? texts().speeches->girl_left_behind : texts().speeches->girl_gives_up, Face::Girl});
        producer.girl = GirlPhase::Talking;
      }
      break;
    case GirlPhase::Talking:
      if (!talking()) producer.girl = GirlPhase::Ready;
      break;
    case GirlPhase::Ready:
    case GirlPhase::Carried: break;
  }
}

bool WalkSession::takeGirl(const WalkInput& input) {
  if (!state_.producer || state_.producer->girl == GirlPhase::Waiting) return false;
  if (state_.producer->girl != GirlPhase::Ready || talk_.conversation) return true;
  if (!(input.attackHeld || input.attackPressed || input.secondaryPressed || input.executePressed)) return true;
  if (!overlaps(reach(player_, *room_), room_->producer->girlBounds)) return true;
  if (player_.inventory.weapon != WeaponKind::None) letGoOfWeapon(player_, state_, -1);
  state_.producer->girl = GirlPhase::Carried;
  for (auto& door : state_.doors) door.barred = false;
  room_->updateGeometry(state_);
  return true;
}

void WalkSession::appendProducerDraws(std::vector<SpriteDraw>& draws) const {
  if (!room_->producer) return;
  const auto& art = *room_->producer;
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  if (!state_.producer) {
    draws.push_back(art.gate);
    draws.push_back(art.idle);
    draws.push_back(art.girl.front());
    return;
  }
  const auto& producer = *state_.producer;
  draws.push_back(art.openGate);
  draws.push_back(art.chair);
  draws.push_back(art.jacket);

  if (producer.girl != GirlPhase::Carried) {
    const bool speaks = producer.girl == GirlPhase::Talking;
    draws.push_back(art.girl[speaks ? 1 + static_cast<usize>(ticks * 0.1F) % (art.girl.size() - 1) : 0]);
    if (producer.girl == GirlPhase::Ready) {
      auto arrow = art.arrow;
      arrow.position = art.girl.front().position + glm::vec2(-20 + 4 * gm::cosine(ticks * 8), 0);
      arrow.rotation = 90;
      draws.push_back(std::move(arrow));
    }
  }

  const auto append = [&](SpriteDraw pose) {
    pose.position = producer.position;
    pose.rotation = producer.direction;
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  const auto frameOf = [&](const std::vector<SpriteDraw>& frames, f32 frame) {
    return frames[static_cast<usize>(frame) % frames.size()];
  };
  switch (producer.phase) {
    case ProducerPhase::Arrival:
    case ProducerPhase::Greeting:
    case ProducerPhase::Fight:
      append(frameOf(art.legs, producer.frame * 2));
      append(frameOf(art.walk, producer.frame));
      break;
    case ProducerPhase::Taunt: append(frameOf(art.taunt, producer.frame)); break;
    case ProducerPhase::Attack: append(frameOf(art.attack, producer.frame)); break;
    case ProducerPhase::Down: append(frameOf(art.shot, producer.frame)); break;
    case ProducerPhase::Rise: append(frameOf(art.rise, producer.frame)); break;
    case ProducerPhase::Beg: append(frameOf(art.beg, producer.frame)); break;
    // The player is in this picture, so it belongs to his pose.
    case ProducerPhase::Finish: break;
    case ProducerPhase::Dead: append(art.corpse); break;
  }
  if (producer.standing()) {
    appendLight(draws, state_.effects, producer.position, art.walk.front().depth, 999);
    // Only shotguns knock him down, so arrows show where they lie.
    for (const auto& weapon : state_.weapons) {
      if (weapon.speed > 0 || (weapon.kind != WeaponKind::Shotgun && weapon.kind != WeaponKind::DoubleBarrel)) continue;
      auto arrow = art.arrow;
      arrow.position = weapon.position + glm::vec2(0, -8 + 4 * gm::cosine(ticks * 8));
      draws.push_back(std::move(arrow));
    }
  }
}

}
