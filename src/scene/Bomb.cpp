#include "Bomb.hpp"

#include "Angles.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"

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

xyz::polymorphic<Scene> BombArt::start(WalkRoomState&) const { return makeScene<BombScene>(*this); }

void BombArt::depths(std::vector<i32>& depths) const {
  for (const auto* draw : {&flames.front(), &smoke.front(), &carrier.front(), &remains.front(), &crater, &tinker.front(), &tinkerBody, &guard,
                           &guardBody, &cables, &brokenCables.front(), &window, &brokenWindow.front(), &leaf.front()}) depths.push_back(draw->depth);
}

void BombScene::hold(SceneHold& hold, const SceneFacts&) const {
  if (blast) hold.musicVolume = blast->musicVolume();
}

void BombScene::blend(const Scene&, f32 amount) {
  if (!blast) return;
  for (auto* const body : {&blast->tinker, &blast->guard}) body->position = glm::mix(body->previous, body->position, amount);
  for (auto& leaf : blast->leaves) leaf.body.position = glm::mix(leaf.body.previous, leaf.body.position, amount);
}

Turn BombScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage != SceneStage::Surroundings) return Turn::Open;
  if (!blast) {
    bool touched = false;
    for (usize index = 0; index < world.state.doors.size(); ++index) touched |= world.room.doors[index].trapped && world.state.doors[index].angle != 0;
    if (!touched) return Turn::Open;
    explode(world);
  }
  auto& bomb = *blast;
  auto& effects = world.state.effects;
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
    if (std::ranges::none_of(world.room.geometry(world.state).obstacles, [&](const auto& box) { return overlaps(shape, box); })) return;
    body.speed = 0;
    addBloodPool(effects, body.position);
  };
  slide(bomb.tinker, art_->tinkerMask, art_->tinkerBody.rotation, 0.1F);
  slide(bomb.guard, art_->guardMask, art_->guardBody.rotation, 0);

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
  return Turn::Open;
}

void BombScene::explode(const SceneWorld& world) {
  const auto& art = *art_;
  auto& effects = world.state.effects;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(effects.random); };
  const auto body = [](glm::vec2 position, f32 direction, f32 speed) { return BombState::Body{position, position, direction, speed}; };
  world.state.sounds.push_back(Sound::Explosion);
  BombState bomb{.tinker = body(art.tinkerBody.position, 45, 2.5F), .guard = body(art.guardBody.position, 270, 3)};
  for (usize index = 0; index < world.state.doors.size(); ++index) {
    const auto& door = world.room.doors[index];
    if (!door.trapped) continue;
    world.state.doors[index].destroyed = true;
    bomb.leaves.push_back({body(door.draw.position, door.horizontal ? 90.0F : 0.0F, between(3, 4))});
  }
  const auto middle = art.carrier.front().position;
  for (i32 index = 0; index < 12; ++index) addDebris(effects, middle, between(0, 360), between(2, 5), 0.1F);
  splashBlood(effects, middle, 24);
  blast = std::move(bomb);

  if (world.player.death || world.player.invulnerable) return;
  const auto player = collisionShape(world.room.playerMask, world.player.position - art.position);
  if (std::ranges::any_of(deadly, [&](const auto& box) { return overlaps(player, box); })) killPlayer(world);
}

void BombScene::killPlayer(const SceneWorld& world) const {
  const auto direction = directionOf(world.player.position - art_->position - glm::vec2(85));
  if (world.player.shield) dropShield(world.player, world.players(), EnemySprite::BackShotgun, 3, direction, 4);
  fall(world.player, world.room, world.state, 6, 0, direction, 5, 1);
  world.player.death->shot = true;
  world.player.inventory.weapon = WeaponKind::None;
  world.player.inventory.ammo = 0;
  splashBlood(world.state.effects, world.player.position, 24);
}

void BombScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = facts.state.effects.ticks;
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
  if (!blast) {
    draws.push_back(art.cables);
    draws.push_back(looped(art.tinker, 0.1F));
    draws.push_back(art.guard);
    shaded(looped(art.carrier, 0.1F));
    shaded(art.window);
    return;
  }

  const auto& bomb = *blast;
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
