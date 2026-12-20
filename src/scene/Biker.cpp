#include "Biker.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr CollisionBox body{-8, -8, 8, 8};
constexpr CollisionBox blade{-4, -4, 4, 4};
// The player stops here, and the doors close behind him.
constexpr f32 arenaLine = 320;
constexpr i32 fightClock = 700;
constexpr f32 orbit = 70;
constexpr f32 tooClose = 32;
constexpr f32 finishDistance = 14;
constexpr f32 swingSpeed = 0.35F;
constexpr f32 crawlSpeed = 0.15F;

// Walls and doors stop the cleaver and the glances of the biker. Furniture does not.
bool solid(const EnemyEnvironment& world, const CollisionShape& shape) {
  if (!clearOfWalls(world, shape)) return true;
  for (usize door = 0; door < world.doors.size(); ++door) {
    if (overlaps(shape, world.doors[door].shape(world.room.doors[door]))) return true;
  }
  return false;
}

bool sees(const EnemyEnvironment& world, glm::vec2 from, glm::vec2 to) {
  const auto delta = to - from;
  const auto samples = static_cast<i32>(std::round(glm::length(delta) / 4));
  for (i32 index = 1; index <= samples; ++index) {
    if (solid(world, collisionShape(body, from + delta * (static_cast<f32>(index) / static_cast<f32>(samples))))) return false;
  }
  return true;
}

// He stands beside the cleaver that sticks in the wall.
glm::vec2 besideCleaver(const Cleaver& cleaver) {
  return cleaver.bounced ? cleaver.position : cleaver.position + 14.0F * directionVector(cleaver.angle + 135);
}

}

bool WalkSession::finishesBiker() const {
  return state_.biker && state_.biker->phase == BikerPhase::Finish;
}

void WalkSession::bikerHolds(SceneHold& hold) const {
  if (!state_.biker) return;
  if (state_.biker->holdsPlayer()) hold.locked = hold.turned = hold.keepsFacing = true;
  if (finishesBiker()) hold.pinned = true;
}

void WalkSession::barDoors(bool barred) {
  for (auto& door : state_.doors) {
    if (barred) door = {};
    door.barred = barred;
  }
  room_->updateGeometry(state_);
}

bool WalkSession::stepCleaver() {
  auto& biker = *state_.biker;
  if (!biker.cleaver) return false;
  auto& cleaver = *biker.cleaver;
  cleaver.previous = cleaver.position;
  if (cleaver.speed <= 0) return false;
  const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
  cleaver.angle += 23;
  const auto along = directionVector(cleaver.direction);
  const auto steps = std::max(1, static_cast<i32>(std::ceil(cleaver.speed)));
  const auto part = along * cleaver.speed / static_cast<f32>(steps);
  for (i32 step = 0; step < steps; ++step) {
    const auto next = cleaver.position + part;
    if (!solid(world, collisionShape(blade, next))) {
      cleaver.position = next;
      if (!dead() && overlaps(collisionShape(blade, next), collisionShape(room_->playerMask, player_.position))) return true;
      continue;
    }
    const bool sideways = solid(world, collisionShape(blade, cleaver.position + glm::vec2(part.x, 0)));
    const auto wall = sideways ? (along.x > 0 ? 0.0F : 180.0F) : (along.y < 0 ? 90.0F : 270.0F);
    const auto pryRoom = collisionShape(room_->biker->pryRoom, cleaver.position - 2.0F * directionVector(wall), wall);
    if (!cleaver.bounced && freePosition(world, pryRoom)) {
      cleaver.angle = wall;
      cleaver.speed = 0;
      shakeCamera(state_.effects, 2);
      state_.sounds.push_back(Sound::WallHit);
      return false;
    }
    if (!cleaver.bounced) state_.sounds.push_back(Sound::Parry);
    cleaver.bounced = true;
    cleaver.direction = directionOf(sideways ? glm::vec2(-along.x, along.y) : glm::vec2(along.x, -along.y));
    cleaver.speed *= 0.5F;
    break;
  }
  if (cleaver.bounced) cleaver.speed = std::max(0.0F, cleaver.speed - 0.5F);
  return false;
}

std::optional<EnemyHit> WalkSession::fightBiker() {
  auto& biker = *state_.biker;
  const auto& art = *room_->biker;
  if (dead()) return std::nullopt;
  if (biker.turnWait > 0) --biker.turnWait;
  biker.wait = biker.wait > 0 ? biker.wait - 1 : fightClock;
  const auto pose = [&](BikerPose next, f32 frame = 0) {
    biker.pose = next;
    biker.frame = frame;
  };
  const auto swing = [&] {
    pose(BikerPose::Swing);
    state_.sounds.push_back(Sound::Swing);
  };
  if (biker.wait == 515 || biker.wait == 315) {
    pose(BikerPose::Draw);
    state_.sounds.push_back(Sound::DrawKnife);
  }
  if (biker.wait == 500 || biker.wait == 300) swing();
  if (biker.wait == 16) pose(BikerPose::Draw);
  if (biker.wait == 1) {
    pose(BikerPose::Toss, 1);
    biker.phase = BikerPhase::Toss;
    biker.tossed = false;
    state_.sounds.push_back(Sound::DrawKnife);
    return std::nullopt;
  }
  if (biker.pose == BikerPose::Draw) return std::nullopt;

  const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
  const auto shape = collisionShape(body, biker.position);
  if (biker.pose == BikerPose::Walk && std::ranges::any_of(state_.weapons, [&](const WeaponDrop& weapon) {
        return weapon.speed > 0 && overlaps(shape, collisionShape(room_->enemyAssets.weaponMask, weapon.position, weapon.angle));
      })) pose(BikerPose::Dodge);
  if (biker.pose != BikerPose::Swing && glm::distance(biker.position, player_.position) < tooClose) swing();
  const bool swings = biker.pose == BikerPose::Swing;
  const bool dodges = biker.pose == BikerPose::Dodge;
  const auto target = player_.position + (swings ? 0.0F : orbit) * directionVector(biker.circle);
  const auto way = target - biker.position;
  const auto distance = glm::length(way);
  const auto speed = dodges ? 6.0F : std::min(swings ? 4.0F : 3.0F, (swings ? 3.0F : 0.0F) + distance * 0.1F);
  biker.direction = directionOf(player_.position - biker.position);
  const auto before = biker.position;
  if (distance > 0) {
    const auto move = way / distance * speed;
    for (const auto step : {glm::vec2(move.x, 0), glm::vec2(0, move.y)}) {
      if (freePosition(world, collisionShape(body, biker.position + step))) biker.position += step;
    }
  }
  if (glm::round(before) == glm::round(biker.position) && biker.turnWait == 0) {
    biker.circleStep = -biker.circleStep;
    biker.turnWait = 20;
  }
  biker.circle += biker.circleStep * (dodges ? 3.0F : 1.0F);
  const auto length = static_cast<f32>(swings ? art.swing.size() : dodges ? art.dodge.size() : art.walk.size());
  biker.frame += swings ? swingSpeed : dodges ? 0.5F : speed * 0.1F;
  if (biker.frame >= length) {
    if (swings || dodges) pose(BikerPose::Walk);
    else biker.frame -= length;
  }
  if (!swings || !overlaps(collisionShape(body, biker.position + 6.0F * directionVector(biker.direction)), collisionShape(room_->playerMask, player_.position))) {
    return std::nullopt;
  }
  return EnemyHit{WeaponKind::Knife, biker.position};
}

void WalkSession::tossCleaver() {
  auto& biker = *state_.biker;
  if (biker.pose == BikerPose::Toss) {
    if (!dead()) biker.direction = directionOf(player_.position - biker.position);
    biker.frame += swingSpeed;
    if (biker.frame >= 2 && !biker.tossed) {
      biker.tossed = true;
      const auto hand = biker.position + 16.0F * directionVector(biker.direction);
      biker.cleaver = Cleaver{.position = hand, .previous = hand, .direction = biker.direction};
      state_.sounds.push_back(Sound::Throw);
    }
    if (biker.frame < static_cast<f32>(room_->biker->toss.size())) return;
    biker.pose = BikerPose::Walk;
    biker.frame = 0;
    return;
  }
  if (!biker.cleaver || biker.cleaver->speed > 0) return;
  const auto target = besideCleaver(*biker.cleaver);
  const auto way = target - biker.position;
  const auto distance = glm::length(way);
  if (distance >= 5) {
    biker.direction = directionOf(way);
    biker.position += way / distance * std::min(3.0F, distance);
    biker.frame = std::fmod(biker.frame + 0.3F, static_cast<f32>(room_->biker->walk.size()));
    return;
  }
  if (biker.cleaver->bounced) {
    resumeBikerFight();
    return;
  }
  biker.phase = BikerPhase::Pry;
  biker.frame = 1;
}

void WalkSession::resumeBikerFight() {
  auto& biker = *state_.biker;
  biker.cleaver.reset();
  biker.phase = BikerPhase::Fight;
  biker.pose = BikerPose::Walk;
  biker.frame = 0;
  biker.wait = fightClock;
  biker.circle = directionOf(biker.position - player_.position);
}

void WalkSession::strikeBiker() {
  auto& biker = *state_.biker;
  const auto& cleaver = *biker.cleaver;
  const auto reach = collisionShape(room_->playerMask, player_.position + 16.0F * directionVector(player_.facing));
  if (!player_.attacking || player_.inventory.weapon != WeaponKind::Club ||
      !overlaps(reach, collisionShape(room_->biker->pryMask, cleaver.position, cleaver.angle))) return;
  state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::WallHit});
  shakeCamera(state_.effects, 5);
  biker.position = besideCleaver(cleaver);
  const auto away = directionOf(biker.position - player_.position);
  spillBlood(state_.effects, biker.position, away, {.sprays = 4, .drops = 3, .clouds = 3});
  biker.frame = 0;
  if (--biker.energy > 0) {
    biker.phase = BikerPhase::Stunned;
    biker.direction = away;
    biker.wait = 100;
  } else {
    biker.phase = BikerPhase::Fall;
    biker.direction = cleaver.angle;
    biker.wait = 30;
    breakHelmet(state_.effects, cleaver.position, cleaver.angle + (player_.scaleY > 0 ? 90.0F : -90.0F));
  }
  biker.cleaver.reset();
}

std::optional<EnemyHit> WalkSession::stepBiker() {
  if (!state_.biker) return std::nullopt;
  auto& biker = *state_.biker;
  const auto& art = *room_->biker;
  biker.previous = biker.position;
  if (stepCleaver()) return EnemyHit{WeaponKind::Knife, biker.cleaver->position - directionVector(biker.cleaver->direction)};
  switch (biker.phase) {
    case BikerPhase::Computer: {
      biker.volume = std::max(0.0F, biker.volume - 0.0019F);
      biker.frame = std::fmod(biker.frame + 0.25F, static_cast<f32>(art.computer.size()));
      const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
      if (dead() || !sees(world, biker.position, player_.position)) break;
      biker.phase = BikerPhase::Entrance;
      biker.position.y -= 4;
      biker.direction = 90;
      biker.frame = 0;
      break;
    }
    case BikerPhase::Entrance:
      if (player_.position.y < arenaLine) {
        player_.position.y += 2;
        player_.facing = player_.strideDirection = 270;
        player_.stride = std::fmod(player_.stride + 0.25F, static_cast<f32>(room_->legs.size()));
        break;
      }
      talk_.sayAsBoss(player_, BossTalk::BikerThreatens, {texts().speeches->biker_threatens, Face::Biker});
      biker.phase = BikerPhase::Threat;
      break;
    case BikerPhase::Threat:
      if (talking()) break;
      barDoors(true);
      biker.phase = BikerPhase::Fight;
      break;
    case BikerPhase::Fight: return fightBiker();
    case BikerPhase::Toss: tossCleaver(); break;
    case BikerPhase::Pry:
      biker.frame += 0.15F;
      strikeBiker();
      if (biker.phase != BikerPhase::Pry || biker.frame < static_cast<f32>(art.pry.size())) break;
      biker.position = besideCleaver(*biker.cleaver);
      resumeBikerFight();
      break;
    case BikerPhase::Stunned:
      if (biker.wait > 0) --biker.wait;
      else if ((biker.frame += 0.25F) >= static_cast<f32>(art.rise.size() - 1)) resumeBikerFight();
      break;
    case BikerPhase::Fall: {
      if (biker.wait > 0) {
        --biker.wait;
        break;
      }
      biker.frame += crawlSpeed;
      if (biker.frame <= static_cast<f32>(art.fall.size() - 1)) break;
      // The two animations have their origins at different places.
      const auto turned = 14.0F * directionVector(biker.direction + 135);
      biker.position += turned;
      biker.phase = BikerPhase::Crawl;
      biker.frame = 0;
      biker.wait = 70;
      talk_.sayAsBoss(player_, BossTalk::BikerDespairs, {texts().speeches->biker_despairs, Face::BikerHurt});
      break;
    }
    case BikerPhase::Crawl: {
      if (talking() || dead()) break;
      const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
      biker.frame = std::fmod(biker.frame + crawlSpeed, static_cast<f32>(art.crawl.size()));
      const auto along = directionVector(biker.direction + 90);
      const bool pulls = (biker.frame > 0 && biker.frame < 3) || (biker.frame > 5 && biker.frame < 9) || biker.frame > 12;
      if (pulls) {
        if (!freePosition(world, collisionShape(body, biker.position + 16.0F * along))) biker.direction += 10;
        if (freePosition(world, collisionShape(body, biker.position + 0.5F * along))) biker.position += 0.5F * along;
      }
      if (biker.wait > 0) --biker.wait;
      if (biker.wait > 0 || player_.inventory.weapon != WeaponKind::Club || glm::distance(biker.position, player_.position) >= finishDistance) break;
      biker.phase = BikerPhase::Finish;
      biker.frame = 0;
      player_.position = biker.position;
      player_.facing = biker.direction + 90;
      player_.velocity = {0, 0};
      player_.attacking = false;
      player_.secondaryHold = 0;
      break;
    }
    case BikerPhase::Finish: {
      const auto before = biker.frame;
      const auto face = player_.position + 18.0F * directionVector(player_.facing);
      biker.frame += 0.2F;
      if (before < 11 && biker.frame >= 11) {
        state_.sounds.insert(state_.sounds.end(), {Sound::Punch, Sound::DoorHit, Sound::Neck, Sound::Hit});
        shakeCamera(state_.effects, 5);
        pierceBody(state_.effects, face, 4);
        splashBlood(state_.effects, face, 16);
        biker.hurt = 1;
      }
      if (biker.hurt > 0) biker.hurt = std::min(3.0F, biker.hurt + 0.25F);
      if (biker.frame < static_cast<f32>(art.finish.size() - 1)) break;
      addBloodPool(state_.effects, face);
      biker.phase = BikerPhase::Dead;
      biker.direction = player_.facing;
      player_.reload = 20;
      for (i32 pixel = 0; pixel < 16 && !placeFree(player_, ground(), player_.position); ++pixel) player_.position -= directionVector(player_.facing);
      barDoors(false);
      completeMission();
      break;
    }
    case BikerPhase::Dead: break;
  }
  return std::nullopt;
}

// The source has only one club. Thrown under the big table it is out of reach, and then nothing can end the fight.
bool WalkSession::offersClub() const {
  return room_->golfBag && (!state_.clubTaken || player_.inventory.unarmed());
}

bool WalkSession::takeClub() {
  if (!offersClub() || !overlaps(collisionShape(room_->playerMask, player_.position), room_->golfBag->bounds)) return false;
  if (player_.inventory.weapon != WeaponKind::None) letGoOfWeapon(player_, state_, 1);
  state_.clubTaken = true;
  player_.inventory = {WeaponKind::Club, 0};
  player_.reload = 10;
  player_.attacking = false;
  state_.sounds.push_back(Sound::PickUp);
  return true;
}

void WalkSession::appendBikerDraws(std::vector<SpriteDraw>& draws) const {
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  if (const auto& bag = room_->golfBag) {
    const auto& picture = bag->frames[state_.clubTaken ? 1 : 0];
    if (!offersClub() || dead()) {
      draws.push_back(picture);
    } else {
      appendTreasure(draws, picture, ticks * 4);
      auto arrow = bag->arrow;
      arrow.position += glm::vec2(0, 4 * gm::cosine(ticks * 8) - 12);
      draws.push_back(std::move(arrow));
    }
  }
  if (!state_.biker) return;
  const auto& biker = *state_.biker;
  const auto& art = *room_->biker;
  const auto shaded = [&](SpriteDraw pose, glm::vec2 position, f32 rotation) {
    pose.position = position;
    pose.rotation = rotation;
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  const auto at = [](const std::vector<SpriteDraw>& frames, f32 frame) -> const SpriteDraw& {
    return frames[std::min(static_cast<usize>(frame), frames.size() - 1)];
  };
  // The player must not lose his only weapon in this fight.
  if (biker.phase != BikerPhase::Computer && biker.phase != BikerPhase::Dead) {
    for (const auto& weapon : state_.weapons) {
      if (weapon.speed > 0) continue;
      auto arrow = art.arrow;
      arrow.position = weapon.position + glm::vec2(0, 4 * gm::cosine(ticks * 8) - 8);
      draws.push_back(std::move(arrow));
    }
  }
  if (biker.cleaver && biker.phase != BikerPhase::Pry) shaded(art.cleaver, biker.cleaver->position, biker.cleaver->angle);
  switch (biker.phase) {
    case BikerPhase::Computer: shaded(at(art.computer, biker.frame), biker.position, 0); return;
    case BikerPhase::Pry: shaded(at(art.pry, biker.frame), biker.cleaver->position, biker.cleaver->angle); return;
    case BikerPhase::Stunned: shaded(at(art.rise, biker.frame), biker.position, biker.direction); return;
    case BikerPhase::Fall: shaded(at(art.fall, biker.frame), biker.position, biker.direction); return;
    case BikerPhase::Crawl: shaded(at(art.crawl, biker.frame), biker.position, biker.direction); return;
    case BikerPhase::Finish: shaded(at(art.clubbed, biker.hurt), player_.position, player_.facing); return;
    case BikerPhase::Dead: shaded(art.clubbed.back(), biker.position, biker.direction); return;
    default: break;
  }
  appendLight(draws, state_.effects, biker.position, art.walk.front().depth, 1'000);
  shaded(at(art.legs, std::fmod(biker.frame * 2, static_cast<f32>(art.legs.size()))), biker.position, biker.direction);
  const auto& frames = biker.pose == BikerPose::Draw ? art.draw : biker.pose == BikerPose::Swing ? art.swing :
                       biker.pose == BikerPose::Toss ? art.toss : biker.pose == BikerPose::Dodge ? art.dodge : art.walk;
  shaded(at(frames, biker.frame), biker.position, biker.direction);
}

}
