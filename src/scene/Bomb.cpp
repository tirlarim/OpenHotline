#include "Bomb.hpp"

#include "Angles.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace oh {
namespace {

// Around the position of objExplosion, from the dense parts of the tenth frame of sprRoomExplosion: the room, and the
// flames in front of its four openings. GMX compares the pixels of that frame with the player.
constexpr std::array<CollisionBox, 5> deadly{{{8, 8, 160, 160}, {56, -50, 108, 8}, {160, 60, 202, 108}, {55, 160, 110, 206}, {-22, 58, 8, 106}}};

constexpr i32 smokeGrows = 50;
constexpr i32 smokeStays = 300;

// objDestroyedDoor grows from a closed door to one that lies on the floor.
constexpr f32 leafLies = 9;

f32 flameFrame(i32 steps) {
  return 2 + 0.33F * static_cast<f32>(steps);
}

f32 smokeAmount(i32 steps) {
  if (steps <= smokeStays) return std::min(1.0F, static_cast<f32>(steps) / smokeGrows);
  return std::max(0.0F, 1 - 0.001F * static_cast<f32>(steps - smokeStays));
}

}

f32 BombState::musicVolume() const {
  return std::clamp(0.1F + 0.01F * static_cast<f32>(steps - 240), 0.1F, 1.0F);
}

void WalkSession::stepBomb() {
  if (!room_->bomb) return;
  if (!state_.bomb) {
    bool touched = false;
    for (usize index = 0; index < state_.doors.size(); ++index) touched |= room_->doors[index].trapped && state_.doors[index].angle != 0;
    if (!touched) return;
    explode();
  }
  auto& bomb = *state_.bomb;
  auto& effects = state_.effects;
  ++bomb.steps;
  shakeCamera(effects, std::max(effects.shake, (20 - flameFrame(bomb.steps)) * 2));

  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(effects.random); };
  // A body stops at the first wall and bleeds there.
  const auto slide = [&](BombState::Body& body, CollisionBox mask, f32 angle, f32 friction) {
    body.previous = body.position;
    if (body.speed == 0) return;
    body.position += body.speed * directionVector(body.direction);
    body.speed = std::max(0.0F, body.speed - friction);
    const auto shape = collisionShape(mask, body.position, angle);
    if (std::ranges::none_of(room_->geometry(state_).obstacles, [&](const auto& box) { return overlaps(shape, box); })) return;
    body.speed = 0;
    addBloodPool(effects, body.position);
  };
  slide(bomb.tinker, room_->bomb->tinkerMask, room_->bomb->tinkerBody.rotation, 0.1F);
  slide(bomb.guard, room_->bomb->guardMask, room_->bomb->guardBody.rotation, 0);

  for (auto& [body, frame, broken] : bomb.leaves) {
    body.previous = body.position;
    body.position += body.speed * directionVector(body.direction);
    body.speed = std::max(0.0F, body.speed - 0.15F);
    frame = std::min(leafLies, frame + between(0.3F, 0.5F));
    if (frame < leafLies || broken) continue;
    broken = true;
    const bool upward = body.direction == 90;
    const auto middle = body.position + (upward ? glm::vec2(-16, -30) : glm::vec2(30, -16));
    for (i32 index = 0; index < 6; ++index) {
      const auto place = middle + (upward ? glm::vec2(between(-16, 16), between(-30, 30)) : glm::vec2(between(-30, 30), between(-16, 16)));
      addDebris(effects, place, directionOf(place - middle), between(0, 4), 0.2F);
    }
  }
}

void WalkSession::explode() {
  const auto& art = *room_->bomb;
  auto& effects = state_.effects;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(effects.random); };
  const auto body = [](glm::vec2 position, f32 direction, f32 speed) { return BombState::Body{position, position, direction, speed}; };
  state_.sounds.push_back(Sound::Explosion);
  BombState bomb{.tinker = body(art.tinkerBody.position, 45, 2.5F), .guard = body(art.guardBody.position, 270, 3)};
  for (usize index = 0; index < state_.doors.size(); ++index) {
    const auto& door = room_->doors[index];
    if (!door.trapped) continue;
    state_.doors[index].destroyed = true;
    bomb.leaves.push_back({body(door.draw.position, door.horizontal ? 90.0F : 0.0F, between(3, 4))});
  }
  const auto middle = art.carrier.front().position;
  for (i32 index = 0; index < 12; ++index) addDebris(effects, middle, between(0, 360), between(2, 5), 0.1F);
  splashBlood(effects, middle, 24);
  state_.bomb = std::move(bomb);

  if (player_.death || player_.invulnerable) return;
  const auto player = collisionShape(room_->playerMask, player_.position - art.position);
  if (std::ranges::any_of(deadly, [&](const auto& box) { return overlaps(player, box); })) dieOfBlast();
}

void WalkSession::dieOfBlast() {
  const auto direction = directionOf(player_.position - room_->bomb->position - glm::vec2(85));
  if (player_.shield) dropShield(player_, world(), EnemySprite::BackShotgun, 3, direction, 4);
  fall(player_, *room_, state_, 6, 0, direction, 5, 1);
  player_.death->shot = true;
  player_.inventory.weapon = WeaponKind::None;
  player_.inventory.ammo = 0;
  splashBlood(state_.effects, player_.position, 24);
}

f32 WalkSession::musicVolume() const {
  if (state_.balcony) return balconyVolume();
  return state_.bomb ? state_.bomb->musicVolume() : bikerWaits() ? state_.biker->volume : janitorVolume_;
}

void WalkSession::appendBombDraws(std::vector<SpriteDraw>& draws) const {
  if (!room_->bomb) return;
  const auto& art = *room_->bomb;
  const auto ticks = state_.effects.ticks;
  const auto shaded = [&](const SpriteDraw& pose) {
    auto shade = pose;
    shade.position += glm::vec2(2, 3);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(pose);
  };
  const auto looped = [&](const std::vector<SpriteDraw>& frames, f32 speed) -> const SpriteDraw& {
    return frames[static_cast<usize>(static_cast<f32>(ticks) * speed) % frames.size()];
  };
  if (!state_.bomb) {
    draws.push_back(art.cables);
    draws.push_back(looped(art.tinker, 0.1F));
    draws.push_back(art.guard);
    shaded(looped(art.carrier, 0.1F));
    shaded(art.window);
    return;
  }

  const auto& bomb = *state_.bomb;
  const auto steps = static_cast<usize>(bomb.steps);
  const auto lying = [&](SpriteDraw pose, const BombState::Body& body) {
    pose.position = body.position;
    draws.push_back(std::move(pose));
  };
  draws.push_back(art.crater);
  draws.push_back(looped(art.brokenCables, 0.12F));
  draws.push_back(art.remains[std::min(steps, art.remains.size() - 1)]);
  shaded(art.brokenWindow[std::min(steps, art.brokenWindow.size() - 1)]);
  lying(art.tinkerBody, bomb.tinker);
  lying(art.guardBody, bomb.guard);
  for (const auto& leaf : bomb.leaves) {
    auto pose = art.leaf[static_cast<usize>(leaf.frame)];
    pose.rotation = leaf.body.direction - 90;
    lying(std::move(pose), leaf.body);
  }

  const auto amount = smokeAmount(bomb.steps);
  if (amount > 0) {
    // Each of the four clouds pulses at its own speed.
    constexpr std::array pulses{1.0F, 0.6F, 1.2F, 0.8F};
    for (usize index = 0; index < art.smoke.size(); ++index) {
      auto cloud = art.smoke[index];
      const auto wave = 0.5F + 0.5F * gm::cosine(static_cast<f32>(2 * bomb.steps) * pulses[index] + 90 * static_cast<f32>(index));
      cloud.color = gm::pack(glm::mix(gm::gray, gm::white, wave) * amount);
      cloud.subtract = true;
      draws.push_back(std::move(cloud));
    }
  }
  // The flames cool down from the first frame to the last one, and older flames glow around the new ones.
  const auto frame = static_cast<i32>(flameFrame(bomb.steps));
  const auto flame = [&](i32 index, glm::vec3 hot, glm::vec3 cold) {
    if (index < 0 || index >= static_cast<i32>(art.flames.size())) return;
    auto pose = art.flames[static_cast<usize>(index)];
    pose.color = gm::pack(glm::mix(hot, cold, amount));
    draws.push_back(std::move(pose));
  };
  if (flameFrame(bomb.steps) >= 20) return;
  flame(frame - 2, gm::orange, gm::maroon);
  flame(frame - 1, gm::yellow, gm::orange);
  flame(frame, gm::white, gm::yellow);
}

}
