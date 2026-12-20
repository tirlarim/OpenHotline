#include "Homecoming.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Palette.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/geometric.hpp>

#include <algorithm>

namespace oh {
namespace {

constexpr f32 sight = 100;

// The murderer turns by this much per step, and fires in every third step.
constexpr f32 aimSpeed = 10;
constexpr i32 shotPause = 2;
constexpr f32 muzzle = 16;
constexpr f32 bulletSpeed = 14;
constexpr f32 girlReach = 20;

// The way to the hospital bed, and the place in front of it.
constexpr f32 wayLeft = 288;
constexpr f32 wayRight = 416;
constexpr f32 wayBottom = 320;
constexpr f32 bedside = 64;

constexpr f32 burstSpeed = 0.15F;
constexpr i32 silence = 100;

void appendWithShadow(std::vector<SpriteDraw>& draws, SpriteDraw pose) {
  auto shade = pose;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(pose));
}

}

bool WalkSession::noticedFrom(glm::vec2 watcher, CollisionBox mask, f32 reach) const {
  const auto delta = player_.position - watcher;
  const auto distance = glm::length(delta);
  if (distance > reach) return false;
  if (distance <= 8) return true;
  // scrLook: only walls and doors are in the way. Everybody sees over the furniture and through a window.
  const auto step = delta / distance * 4.0F;
  const auto samples = static_cast<i32>(std::round((distance - 8) / 4));
  for (i32 index = 0; index < samples; ++index) {
    const auto shape = collisionShape(mask, watcher + step * static_cast<f32>(index));
    for (const auto& obstacle : room_->geometry(state_).obstacles) {
      if (overlaps(shape, obstacle) && !room_->low(obstacle)) return false;
    }
    for (usize door = 0; door < state_.doors.size(); ++door) {
      if (overlaps(shape, state_.doors[door].shape(room_->doors[door]))) return false;
    }
  }
  return true;
}

void WalkSession::stepMurder() {
  using Phase = MurderState::Phase;
  auto& murder = *state_.murder;
  const auto& murderer = *room_->murderer;
  if (murder.phase == Phase::Waiting) {
    if (!conversation_ && !murder.girlMet && glm::distance(player_.position, murderer.girl) < girlReach) {
      murder.girlMet = true;
      say({.pages = texts().speeches->dead_girl, .face = Face::DeadGirl});
    }
    if (talking() || !noticedFrom(murderer.position, murderer.mask, sight)) return;
    murder.phase = Phase::Talking;
    say({.pages = texts().speeches->murderer_waits, .face = Face::RatMask});
    return;
  }
  if (murder.phase == Phase::Talking) {
    if (talking()) return;
    murder.phase = Phase::Shooting;
    state_.sounds.push_back(Sound::PickUp);
  }
  murder.angle = turnToward(murder.angle, directionOf(player_.position - murderer.position), aimSpeed);
  if (murder.wait > 0) {
    --murder.wait;
    return;
  }
  murder.wait = shotPause;
  state_.sounds.push_back(Sound::Silencer);
  const auto place = murderer.position + muzzle * directionVector(murder.angle);
  state_.bullets.push_back({.position = place, .previous = place, .origin = place, .direction = murder.angle + randomBetween(state_.random, -2, 2),
                            .speed = bulletSpeed, .hostile = true});
  ejectShell(state_.effects, EffectSprite::PistolShell, murderer.position + muzzle * directionVector(murder.angle - 4), murder.angle - 90);
  shakeCamera(state_.effects, 5);
}

void WalkSession::stepComa() {
  using Phase = ComaState::Phase;
  auto& coma = *state_.coma;
  // The dream begins with noise, which comes back now and then for as long as it lasts.
  if (state_.effects.ticks == 1) startNoise(15);
  if (chance(state_.effects, 100)) startNoise(std::uniform_int_distribution<i32>(2, 9)(state_.effects.random));
  switch (coma.phase) {
    case Phase::Arrival:
      if (!noticedFrom(room_->coma->speaker.front().position, room_->coma->mask, sight)) break;
      coma.phase = Phase::Talking;
      say({.pages = texts().speeches->dream_player_leaves, .face = Face::Dream, .frame = 3});
      break;
    case Phase::Talking:
      if (talking()) break;
      coma.phase = Phase::Awake;
      startNoise(10);
      for (auto& door : state_.doors) door.unlocked = true;
      room_->updateGeometry(state_);
      break;
    case Phase::Awake:
    case Phase::Patient:
      if (player_.position.x <= wayLeft || player_.position.x >= wayRight || player_.position.y >= wayBottom) break;
      if (coma.phase == Phase::Awake) {
        coma.phase = Phase::Patient;
        startNoise(10);
      }
      if (player_.position.y >= bedside) break;
      coma.phase = Phase::Bursting;
      coma.frame = 1;
      player_.velocity = {0, 0};
      break;
    case Phase::Bursting:
      coma.frame += burstSpeed;
      if (coma.frame < static_cast<f32>(room_->coma->burst.size())) break;
      coma.phase = Phase::Dead;
      // The first picture of the animation is the body. The source removes the player and never shows it.
      coma.frame = 0;
      coma.wait = silence;
      startNoise(10);
      break;
    case Phase::Dead:
      if (--coma.wait <= 0) state_.story->over = true;
      break;
  }
}

bool WalkSession::murdered() const {
  return state_.murder && dead();
}

void WalkSession::fallAsleep() {
  state_.story->over = true;
}

i32 WalkSession::fadeSpeed() const {
  // The dream ends slowly, and so does the way out of the hospital.
  if (state_.coma) return state_.effects.ticks % 2;
  if (state_.hospital && room_->hospital->exit) return 1;
  return state_.murder || state_.hospital ? 10 : 5;
}

void WalkSession::homecomingHolds(SceneHold& hold) const {
  if (state_.murder) {
    hold.mortal = hold.quietHud = true;
    // objPlayerMouseHouse is not active any more as soon as the murderer speaks, nor at the end of the dream.
    if (state_.murder->phase != MurderState::Phase::Waiting) hold.locked = hold.looks = true;
  }
  if (!state_.coma) return;
  if (state_.coma->patient()) hold.slowTo(2);
  if (!state_.coma->ends()) return;
  // The end of the dream is out of the hands of the player.
  hold.locked = hold.looks = hold.cameraStops = true;
  hold.turned = hold.keepsFacing = hold.hidesCrosshair = true;
}

const std::vector<SpriteDraw>& WalkSession::walkingLegs() const {
  return state_.coma && state_.coma->patient() ? room_->coma->legs : room_->legs;
}

Fallen WalkSession::fallen() const {
  return {player_.position, player_.death ? player_.death->direction : 0, player_.death ? player_.death->scaleY : 1};
}

void WalkSession::layDown(const Fallen& body) {
  // The room of the dream has three more rows of tiles at the top.
  constexpr glm::vec2 shift{0, 80};
  if (state_.coma) state_.coma->body = {body.position + shift, body.angle, body.side};
}

void WalkSession::appendHomecomingDraws(std::vector<SpriteDraw>& draws) const {
  if (state_.murder) {
    const auto& art = *room_->murderer;
    const auto place = [&](SpriteDraw pose, f32 angle) {
      pose.position = art.position;
      pose.rotation = angle;
      return pose;
    };
    if (state_.murder->phase == MurderState::Phase::Shooting) {
      appendWithShadow(draws, place(art.legs, 0));
      appendWithShadow(draws, place(art.aiming, state_.murder->angle));
    } else {
      appendWithShadow(draws, place(art.sitting, 0));
    }
    draws.push_back(place(art.head, state_.murder->angle));
  }
  if (!state_.coma) return;
  const auto& speaker = room_->coma->speaker;
  appendWithShadow(draws, speaker[static_cast<usize>(state_.effects.ticks) % speaker.size()]);
  auto body = room_->deathFrames[4].front();
  body.position = state_.coma->body.position;
  body.rotation = state_.coma->body.angle;
  body.scale.y = state_.coma->body.side;
  appendWithShadow(draws, std::move(body));
}

void WalkSession::appendDreamerDraws(std::vector<SpriteDraw>& draws) const {
  const auto& art = *room_->coma;
  const auto& coma = *state_.coma;
  const auto place = [&](SpriteDraw pose, f32 angle) {
    pose.position = player_.position;
    pose.rotation = angle;
    return pose;
  };
  if (coma.phase != ComaState::Phase::Dead) appendLight(draws, player_.position, art.walk.front().depth, 0);
  if (!coma.ends()) appendWithShadow(draws, place(art.legs[static_cast<usize>(player_.stride) % art.legs.size()], player_.strideDirection));
  const auto& frames = coma.ends() ? art.burst : art.walk;
  appendWithShadow(draws, place(frames[static_cast<usize>(coma.ends() ? coma.frame : player_.stride * 0.5F) % frames.size()], player_.facing));
}

}
