#include "Producer.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "EnemyRules.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"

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

xyz::polymorphic<Scene> ProducerArt::start(WalkRoomState&) const { return makeScene<ProducerScene>(*this); }

void ProducerArt::depths(std::vector<i32>& depths) const {
  for (const auto* draw : {&idle, &chair, &jacket, &gate, &corpse, &walk.front(), &shot.front(), &finish.front(), &girl.front(), &carry.front()}) depths.push_back(draw->depth);
}

void ProducerScene::hold(SceneHold& hold, const SceneFacts&) const {
  if (!producer) return;
  hold.storyHud = hold.lit = true;
  hold.speaker = producer->phase == ProducerPhase::Dead ? art_->girl.front().position : producer->position - glm::vec2(0, 32);
  if (producer->phase == ProducerPhase::Finish) hold.locked = hold.pinned = hold.turned = hold.keepsFacing = true;
  if (carriesGirl()) hold.slowTo(1.5F);
}

void ProducerScene::report(Progress& progress, const WalkRoomState&) const {
  // The player does not leave without the girl.
  progress.objectiveDone = progress.carReady = carriesGirl();
  if (producer) progress.stairsOpen = false;
}

void ProducerScene::reshape(RoomShape& shape) const {
  if (!producer) return;
  shape.opened.push_back(art_->gateBounds);
  shape.closed.push_back(art_->chairBounds);
}

void ProducerScene::blend(const Scene&, f32 amount) {
  if (producer) producer->position = blendPosition(producer->previous, producer->position, amount);
}

std::optional<Music> ProducerScene::music(const WalkRoomState&) const {
  return producer && producer->phase != ProducerPhase::Arrival ? std::optional(Music::Release) : std::nullopt;
}

std::optional<PlayerPose> ProducerScene::playerPose(const SceneFacts& facts) const {
  if (carriesGirl()) return carrying(facts.room, facts.player, art_->carry);
  if (!producer || producer->phase != ProducerPhase::Finish) return std::nullopt;
  PlayerPose pose;
  play(pose, facts.room, facts.player, art_->finish, producer->frame, MaskPose::ProducerFinish);
  return pose;
}

bool ProducerScene::stopBullet(const Bullet& bullet, const CollisionShape& shape, const WalkRoom&, WalkRoomState& state) {
  if (!producer || !producer->standing() || !overlaps(shape, collisionShape(art_->mask, producer->position))) return false;
  ++producer->bullets;
  producer->push += directionVector(bullet.direction);
  hitWall(state.effects, bullet.position, bullet.direction);
  return true;
}

Turn ProducerScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Arrival && world.state.missionDone && !producer) meet(world);
  if (stage == SceneStage::Press && takeGirl(world)) return Turn::Taken;
  if (stage != SceneStage::Opponents) return Turn::Open;
  if (const auto blow = act(world); !world.blow) world.blow = blow;
  return Turn::Open;
}

void ProducerScene::meet(const SceneWorld& world) {
  // objBoss1Spawn puts him in front of his chair.
  const auto seat = art_->idle.position + glm::vec2(8, 16);
  producer.emplace(seat, seat);
  // The gate opens, and the front door closes.
  for (usize index = 0; index < world.state.doors.size(); ++index) {
    auto& door = world.state.doors[index];
    if (world.room.doors[index].draw.position.x >= 80) continue;
    door = {};
    door.barred = true;
  }
  world.room.updateGeometry(world.state);
}

void ProducerScene::beginFinish(const SceneWorld& world) {
  if (world.player.inventory.weapon != WeaponKind::None) letGoOfWeapon(world.player, world.state, 1);
  producer->phase = ProducerPhase::Finish;
  producer->frame = 0;
  world.player.position = producer->position;
  world.player.facing = producer->direction;
  world.player.velocity = {0, 0};
  world.player.attacking = false;
  world.player.secondaryHold = 0;
  world.player.wounds = 0;
}

std::optional<EnemyHit> ProducerScene::act(const SceneWorld& world) {
  if (!producer) return std::nullopt;
  producer->previous = producer->position;
  const auto bullets = std::exchange(producer->bullets, 0);
  const auto push = std::exchange(producer->push, {0, 0});
  if (producer->standing() && bullets > 1) {
    producer->weak = producer->strength <= 1;
    producer->beaten = producer->strength <= 0;
    --producer->strength;
    producer->phase = ProducerPhase::Down;
    producer->direction = directionOf(push);
    producer->speed = 1;
    producer->wait = producer->beaten ? 90 : 60;
    producer->frame = producer->weak ? 1 : 0;
    producer->path.clear();
    return std::nullopt;
  }
  if (producer->standing() && bullets == 1 && producer->taunts == 0) {
    producer->phase = ProducerPhase::Taunt;
    producer->frame = 0;
    producer->taunts = 1;
  }

  const auto distance = glm::distance(producer->position, world.player.position);
  switch (producer->phase) {
    case ProducerPhase::Arrival:
      if (--producer->wait > 0) break;
      world.talk.sayAsBoss(world.player, BossTalk::ProducerGreets, {texts().speeches->producer_greets, Face::Producer});
      producer->phase = ProducerPhase::Greeting;
      break;
    case ProducerPhase::Greeting:
      if (world.talk.talking()) break;
      producer->phase = ProducerPhase::Fight;
      producer->wait = 30;
      break;
    case ProducerPhase::Taunt:
      producer->frame += 0.15F;
      if (producer->frame >= 4) producer->phase = ProducerPhase::Fight;
      break;
    case ProducerPhase::Attack:
      producer->frame += 0.25F;
      if (producer->frame >= static_cast<f32>(art_->attack.size())) {
        producer->phase = ProducerPhase::Fight;
        producer->frame = 0;
      }
      if (!world.player.death && distance < strikeDistance) return EnemyHit{WeaponKind::Club, producer->position};
      break;
    case ProducerPhase::Fight: return fight(world);
    case ProducerPhase::Down: slide(world); break;
    case ProducerPhase::Rise:
      producer->frame += 0.2F;
      if (producer->frame < 5) break;
      producer->phase = ProducerPhase::Fight;
      producer->frame = 0;
      producer->wait = 30;
      producer->taunts = 0;
      break;
    case ProducerPhase::Beg:
      producer->frame = producer->frame < 7.3F ? producer->frame + 0.125F : 4;
      if (!world.talk.talking() && !world.player.death && distance < finishDistance) beginFinish(world);
      break;
    case ProducerPhase::Finish: finish(world); break;
    case ProducerPhase::Dead: stepGirl(world); break;
  }
  return std::nullopt;
}

std::optional<EnemyHit> ProducerScene::fight(const SceneWorld& world) {
  const auto distance = glm::distance(producer->position, world.player.position);
  if (world.player.death) return std::nullopt;
  if (distance < strikeDistance) {
    // He catches every weapon that the player swings at him.
    if (!world.player.attacking || world.player.inventory.unarmed() || isGun(world.player.inventory.weapon)) {
      producer->phase = ProducerPhase::Attack;
      producer->frame = 0;
      return EnemyHit{WeaponKind::Club, producer->position};
    }
    world.state.sounds.push_back(Sound::Parry);
    letGoOfWeapon(world.player, world.state, 1);
    world.player.attacking = false;
    if (producer->taunts < 2) {
      producer->phase = ProducerPhase::Taunt;
      producer->frame = 0;
      producer->taunts = 2;
      return std::nullopt;
    }
  }
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  const auto follow = [&] {
    while (producer->waypoint < producer->path.size()) {
      const auto way = producer->path[producer->waypoint] - producer->position;
      const auto length = glm::length(way);
      if (length < 0.05F) {
        ++producer->waypoint;
        continue;
      }
      producer->direction = directionOf(way);
      producer->position += way / length * std::min(pathSpeed, length);
      producer->frame += 0.3F;
      return;
    }
  };
  if (producer->wait > 0) {
    --producer->wait;
    follow();
  } else if (openWay(around, producer->position, world.player.position)) {
    producer->path.clear();
    producer->direction = directionOf(world.player.position - producer->position);
    producer->position += std::min(chargeSpeed, distance) * directionVector(producer->direction);
    producer->frame += 0.3F;
  } else {
    producer->wait = 20;
    const auto goal = world.player.position + glm::vec2(randomBetween(world.state.random, -32, 32), randomBetween(world.state.random, -32, 32));
    producer->path = around.geometry.navigation.path(producer->position, goal);
    producer->waypoint = 0;
    follow();
  }
  return std::nullopt;
}

void ProducerScene::slide(const SceneWorld& world) {
  const auto distance = glm::distance(producer->position, world.player.position);
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  const auto next = producer->position + producer->speed * directionVector(producer->direction);
  if (freePosition(around, collisionShape(art_->mask, next))) producer->position = next;
  else producer->speed = 0;
  producer->speed = std::max(0.0F, producer->speed - 0.1F);
  if (producer->wait > 0) --producer->wait;
  if (!world.player.death && producer->weak && distance < finishDistance) {
    beginFinish(world);
  } else if (producer->speed == 0 && producer->wait == 0) {
    producer->phase = producer->beaten ? ProducerPhase::Beg : ProducerPhase::Rise;
    producer->frame = 0;
    if (producer->beaten && !world.player.death) world.talk.sayAsBoss(world.player, BossTalk::ProducerPleads, {texts().speeches->producer_pleads, Face::ProducerHurt});
  }
}

void ProducerScene::finish(const SceneWorld& world) {
  const auto before = producer->frame;
  const auto face = producer->position + 24.0F * directionVector(producer->direction);
  producer->frame += 0.15F;
  if (before <= 13 && producer->frame > 13) {
    world.state.sounds.push_back(Sound::Hit);
    pierceBody(world.state.effects, face, 2);
  }
  if (producer->frame < 29) return;
  addBloodPool(world.state.effects, face);
  producer->phase = ProducerPhase::Dead;
  world.player.reload = 20;
  for (i32 pixel = 0; pixel < 16 && !placeFree(world.player, world.players().ground(), world.player.position); ++pixel) world.player.position -= directionVector(world.player.facing);
}

void ProducerScene::stepGirl(const SceneWorld& world) {
  switch (producer->girl) {
    case GirlPhase::Waiting:
      if (producer->girlWait > 0) {
        --producer->girlWait;
      } else if (leaves(world.player.position) || glm::distance(world.player.position, art_->girl.front().position) < 64) {
        world.talk.say(world.player, {leaves(world.player.position) ? texts().speeches->girl_left_behind : texts().speeches->girl_gives_up, Face::Girl});
        producer->girl = GirlPhase::Talking;
      }
      break;
    case GirlPhase::Talking:
      if (!world.talk.talking()) producer->girl = GirlPhase::Ready;
      break;
    case GirlPhase::Ready:
    case GirlPhase::Carried: break;
  }
}

bool ProducerScene::takeGirl(const SceneWorld& world) {
  const auto& input = world.input;
  if (!producer || producer->girl == GirlPhase::Waiting) return false;
  if (producer->girl != GirlPhase::Ready || world.talk.conversation) return true;
  if (!(input.attackHeld || input.attackPressed || input.secondaryPressed || input.executePressed)) return true;
  if (!overlaps(reach(world.player, world.room), art_->girlBounds)) return true;
  if (world.player.inventory.weapon != WeaponKind::None) letGoOfWeapon(world.player, world.state, -1);
  producer->girl = GirlPhase::Carried;
  for (auto& door : world.state.doors) door.barred = false;
  world.room.updateGeometry(world.state);
  return true;
}

void ProducerScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  if (!producer) {
    draws.push_back(art.gate);
    draws.push_back(art.idle);
    draws.push_back(art.girl.front());
    return;
  }
  draws.push_back(art.openGate);
  draws.push_back(art.chair);
  draws.push_back(art.jacket);

  if (producer->girl != GirlPhase::Carried) {
    const bool speaks = producer->girl == GirlPhase::Talking;
    draws.push_back(art.girl[speaks ? 1 + static_cast<usize>(ticks * 0.1F) % (art.girl.size() - 1) : 0]);
    if (producer->girl == GirlPhase::Ready) {
      auto arrow = art.arrow;
      arrow.position = art.girl.front().position + glm::vec2(-20 + 4 * gm::cosine(ticks * 8), 0);
      arrow.rotation = 90;
      draws.push_back(std::move(arrow));
    }
  }

  const auto append = [&](SpriteDraw pose) {
    pose.position = producer->position;
    pose.rotation = producer->direction;
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  const auto frameOf = [&](const std::vector<SpriteDraw>& frames, f32 frame) {
    return frames[static_cast<usize>(frame) % frames.size()];
  };
  switch (producer->phase) {
    case ProducerPhase::Arrival:
    case ProducerPhase::Greeting:
    case ProducerPhase::Fight:
      append(frameOf(art.legs, producer->frame * 2));
      append(frameOf(art.walk, producer->frame));
      break;
    case ProducerPhase::Taunt: append(frameOf(art.taunt, producer->frame)); break;
    case ProducerPhase::Attack: append(frameOf(art.attack, producer->frame)); break;
    case ProducerPhase::Down: append(frameOf(art.shot, producer->frame)); break;
    case ProducerPhase::Rise: append(frameOf(art.rise, producer->frame)); break;
    case ProducerPhase::Beg: append(frameOf(art.beg, producer->frame)); break;
    // The player is in this picture, so it belongs to his pose.
    case ProducerPhase::Finish: break;
    case ProducerPhase::Dead: append(art.corpse); break;
  }
  if (producer->standing()) {
    appendLight(draws, facts.state.effects, producer->position, art.walk.front().depth, 999);
    // Only shotguns knock him down, so arrows show where they lie.
    for (const auto& weapon : facts.state.weapons) {
      if (weapon.speed > 0 || (weapon.kind != WeaponKind::Shotgun && weapon.kind != WeaponKind::DoubleBarrel)) continue;
      auto arrow = art.arrow;
      arrow.position = weapon.position + glm::vec2(0, -8 + 4 * gm::cosine(ticks * 8));
      draws.push_back(std::move(arrow));
    }
  }
}

}
