#include "Ledge.hpp"

#include "Angles.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "PlayerView.hpp"
#include "Talk.hpp"
#include "Texts.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// The secrets of the hotel: the way over the ledge, the two janitors and the fire axe.
namespace oh {
namespace {

constexpr f32 climbSpeed = 0.2F;
constexpr f32 climbOutEnds = 19;
constexpr f32 climbOverEnds = 10;
// The player cannot go further along the wall. At its lower end is the balcony.
constexpr f32 ledgeTop = 192;
constexpr f32 ledgeBottom = 464;
constexpr glm::vec2 balcony{30, 34};
constexpr f32 janitorSight = 80;

}

xyz::polymorphic<Scene> HotelArt::start() const { return makeScene<HotelScene>(*this); }

void HotelArt::depths(std::vector<i32>& depths) const {
  if (axeCase) depths.push_back(axeCase->frames.front().depth);
  if (!ledge) return;
  for (const auto* draw : {&ledge->window, &ledge->casement.front(), &ledge->walk.front()}) depths.push_back(draw->depth);
}

void HotelScene::hold(SceneHold& hold, const SceneFacts&) const {
  if (walk) hold.safe = hold.keepsFacing = true;
  hold.musicVolume = volume_;
}

Turn HotelScene::step(SceneStage stage, const SceneWorld& world) {
  const auto& story = world.state.story;
  if (stage == SceneStage::Talks && story && !story->over) meetJanitor(world);
  if (stage == SceneStage::Fixtures) openAxeCase(world);
  if (stage == SceneStage::Use && world.input.attackPressed && openWindow(world)) return Turn::Taken;
  if (stage != SceneStage::Surroundings) return Turn::Open;
  if (art_->janitor) volume_ = hotel.janitorMet && world.talk.talking() ? std::max(0.35F, volume_ - 0.01F) : std::min(1.0F, volume_ + 0.05F);
  if (hotel.windowSteps) ++*hotel.windowSteps;
  if (!walk) return Turn::Open;
  walkOutside(world);
  // Nobody sees him there.
  stepEnemies(world.room, std::nullopt, world.state, world.score);
  restAt(world.view, world.room, world.player.position);
  return Turn::Taken;
}

bool HotelScene::openWindow(const SceneWorld& world) {
  const auto& ledge = art_->ledge;
  if (!ledge || hotel.windowSteps || !overlaps(collisionShape(world.room.playerMask, world.player.position), ledge->touch)) return false;
  letGoOfWeapon(world.player, world.state, -1);
  hotel.windowSteps = 0;
  world.player.position = ledge->start;
  world.player.velocity = {0, 0};
  world.player.facing = 0;
  world.player.attacking = false;
  world.player.secondaryHold = 0;
  world.player.lock.reset();
  walk.emplace();
  return true;
}

void HotelScene::walkOutside(const SceneWorld& world) {
  const auto& input = world.input;
  world.player.facing = 0;
  const bool listening = world.talk.talking();
  world.talk.step(world.player, input);
  switch (walk->phase) {
    case LedgeWalk::Phase::Out:
      walk->frame += climbSpeed;
      if (walk->frame >= climbOutEnds) walk = LedgeWalk{LedgeWalk::Phase::Along};
      break;
    case LedgeWalk::Phase::Along:
      meetJanitor(world);
      if (listening || world.talk.talking() || input.movement.y == 0) break;
      walk->frame += climbSpeed;
      world.player.position.y = std::max(ledgeTop, world.player.position.y + std::copysign(1.0F, input.movement.y));
      if (world.player.position.y >= ledgeBottom) walk = LedgeWalk{LedgeWalk::Phase::Over};
      break;
    case LedgeWalk::Phase::Over:
      walk->frame += climbSpeed;
      if (walk->frame < climbOverEnds) break;
      walk.reset();
      world.player.position += balcony;
      world.player.reload = 20;
      break;
  }
}

void HotelScene::meetJanitor(const SceneWorld& world) {
  if (!art_->janitor || hotel.janitorMet) return;
  const auto& janitor = *art_->janitor;
  const auto delta = world.player.position - janitor.position;
  if (glm::length(delta) >= janitorSight) return;
  // The one in the suite works behind a window and sees only what is right in front of it.
  if (walk && std::abs(std::remainder(directionOf(delta), 360.0F)) > 15) return;
  hotel.janitorMet = true;
  world.talk.say(world.player, {.pages = texts().speeches->janitor, .face = janitor.face, .frame = 0});
}

void HotelScene::openAxeCase(const SceneWorld& world) {
  if (!art_->axeCase || hotel.axeTaken || !overlaps(collisionShape(world.room.playerMask, world.player.position), art_->axeCase->touch)) return;
  hotel.axeTaken = true;
  world.state.sounds.push_back(Sound::DoorOpen);
  world.state.weapons.push_back({WeaponKind::Axe, art_->axeCase->drop, 0, 0, 90, 1, 1, 0});
}

const std::vector<SpriteDraw>& HotelScene::frames() const {
  const auto& art = *art_->ledge;
  return walk->phase == LedgeWalk::Phase::Out ? art.climbOut : walk->phase == LedgeWalk::Phase::Along ? art.walk : art.climbOver;
}

std::optional<PlayerPose> HotelScene::playerPose(const SceneFacts& facts) const {
  if (!walk) return std::nullopt;
  const auto& player = facts.player;
  const auto frame = static_cast<usize>(walk->frame) % frames().size();
  const auto& body = frames()[frame];
  PlayerPose pose;
  pose.parts.push_back({.sprite = &body});
  if (!player.masked) return pose;
  const bool over = walk->phase == LedgeWalk::Phase::Over;
  const auto maskPose = over ? MaskPose::ClimbOver : walk->phase == LedgeWalk::Phase::Out ? MaskPose::ClimbOut : MaskPose::Ledge;
  // He turns to the balcony while he climbs over the rail.
  pose.parts.push_back({.sprite = &facts.room.masks.at(static_cast<usize>(player.mask)), .direction = !over || walk->frame < 2 ? 0.0F : walk->frame < 3 ? -45.0F : -90.0F,
                        .place = player.position + maskOffset(maskPose, frame), .depth = body.depth, .shadow = PlayerPose::maskShadow});
  return pose;
}

void HotelScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  if (const auto& axe = art_->axeCase) draws.push_back(axe->frames[hotel.axeTaken ? 1 : 0]);
  if (!art_->ledge) return;
  const auto& ledge = *art_->ledge;
  if (const auto steps = hotel.windowSteps) {
    draws.push_back(ledge.sill);
    const auto frame = std::clamp(*steps - 15, 0, static_cast<i32>(ledge.casement.size()) - 1);
    auto casement = ledge.casement[static_cast<usize>(frame)];
    casement.color = static_cast<u32>(std::lround(255 * (1 - 0.1F * static_cast<f32>(frame)))) << 24 | 0xffffff;
    draws.push_back(std::move(casement));
    return;
  }
  if (ledge.shadow) {
    auto shade = ledge.window;
    shade.position += *ledge.shadow;
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
  }
  draws.push_back(ledge.window);
  auto arrow = ledge.arrow;
  arrow.position.x += 3 * gm::cosine(static_cast<f32>(facts.state.effects.ticks) * 4);
  draws.push_back(std::move(arrow));
}

}
