#include "Homecoming.hpp"

#include "Angles.hpp"
#include "Effects.hpp"
#include "EnemyRules.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "WalkRoom.hpp"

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

xyz::polymorphic<Scene> MurderArt::start(WalkRoomState&) const { return makeScene<MurderScene>(*this); }

void MurderArt::depths(std::vector<i32>& depths) const { depths.push_back(sitting.depth); }

void MurderScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  const bool waits = murder.phase == MurderState::Phase::Waiting;
  hold.mortal = hold.quietHud = true;
  hold.fadeSpeed = 10;
  hold.speaker = waits ? facts.player.position : art_->position;
  // objPlayerMouseHouse is not active any more as soon as the murderer speaks.
  if (!waits) hold.locked = hold.looks = true;
}

Turn MurderScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Opening && world.player.death && !murder.over) {
    murder.over = true;
    // He falls like this in the dream, too.
    world.player.death->sprite = 4;
    world.player.death->frame = 0;
  }
  if (stage == SceneStage::Talks) act(world);
  if (stage != SceneStage::Retry || !world.player.death) return Turn::Open;
  // The dead player does not get another try. He dreams.
  world.state.story->over = true;
  return Turn::Taken;
}

void MurderScene::act(const SceneWorld& world) {
  using Phase = MurderState::Phase;
  const auto& murderer = *art_;
  if (murder.phase == Phase::Waiting) {
    if (!world.talk.conversation && !murder.girlMet && glm::distance(world.player.position, murderer.girl) < girlReach) {
      murder.girlMet = true;
      world.talk.say(world.player, {.pages = texts().speeches->dead_girl, .face = Face::DeadGirl});
    }
    if (world.talk.talking() || !noticedFrom(world.player, world.players().ground(), murderer.position, murderer.mask, sight)) return;
    murder.phase = Phase::Talking;
    world.talk.say(world.player, {.pages = texts().speeches->murderer_waits, .face = Face::RatMask});
    return;
  }
  if (murder.phase == Phase::Talking) {
    if (world.talk.talking()) return;
    murder.phase = Phase::Shooting;
    world.state.sounds.push_back(Sound::PickUp);
  }
  murder.angle = turnToward(murder.angle, directionOf(world.player.position - murderer.position), aimSpeed);
  if (murder.wait > 0) {
    --murder.wait;
    return;
  }
  murder.wait = shotPause;
  world.state.sounds.push_back(Sound::Silencer);
  const auto place = murderer.position + muzzle * directionVector(murder.angle);
  world.state.bullets.push_back({.position = place, .previous = place, .origin = place, .direction = murder.angle + randomBetween(world.state.random, -2, 2),
                            .speed = bulletSpeed, .hostile = true});
  ejectShell(world.state.effects, EffectSprite::PistolShell, murderer.position + muzzle * directionVector(murder.angle - 4), murder.angle - 90);
  shakeCamera(world.state.effects, 5);
}

void MurderScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts&) const {
  const auto& art = *art_;
  const auto place = [&](SpriteDraw pose, f32 angle) {
    pose.position = art.position;
    pose.rotation = angle;
    return pose;
  };
  if (murder.phase == MurderState::Phase::Shooting) {
    appendWithShadow(draws, place(art.legs, 0));
    appendWithShadow(draws, place(art.aiming, murder.angle));
  } else {
    appendWithShadow(draws, place(art.sitting, 0));
  }
  draws.push_back(place(art.head, murder.angle));
}

xyz::polymorphic<Scene> ComaArt::start(WalkRoomState& state) const {
  // Nobody switches the lights of the dream.
  for (auto& light : state.story->lights) light.target = 1;
  return makeScene<ComaScene>(*this);
}

void ComaArt::depths(std::vector<i32>& depths) const {
  for (const auto* frames : {&speaker, &walk}) depths.push_back(frames->front().depth);
}

void ComaScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  hold.keepsBars = !facts.talk.conversation;
  hold.speaker = art_->speaker.front().position;
  // The dream ends slowly.
  hold.fadeSpeed = facts.state.effects.ticks % 2;
  hold.gone = coma.phase == ComaState::Phase::Dead;
  if (coma.patient()) {
    hold.slowTo(2);
    hold.legs = &art_->legs;
    hold.paleSky = true;
  }
  if (!coma.ends()) return;
  // The end of the dream is out of the hands of the player.
  hold.locked = hold.looks = hold.cameraStops = true;
  hold.turned = hold.keepsFacing = hold.hidesCrosshair = true;
}

Turn ComaScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) dream(world);
  return Turn::Open;
}

void ComaScene::dream(const SceneWorld& world) {
  using Phase = ComaState::Phase;
  // The dream begins with noise, which comes back now and then for as long as it lasts.
  if (world.state.effects.ticks == 1) world.state.startNoise(15);
  if (chance(world.state.effects, 100)) world.state.startNoise(std::uniform_int_distribution<i32>(2, 9)(world.state.effects.random));
  switch (coma.phase) {
    case Phase::Arrival:
      if (!noticedFrom(world.player, world.players().ground(), art_->speaker.front().position, art_->mask, sight)) break;
      coma.phase = Phase::Talking;
      world.talk.say(world.player, {.pages = texts().speeches->dream_player_leaves, .face = Face::Dream, .frame = 3});
      break;
    case Phase::Talking:
      if (world.talk.talking()) break;
      coma.phase = Phase::Awake;
      world.state.startNoise(10);
      for (auto& door : world.state.doors) door.unlocked = true;
      world.room.updateGeometry(world.state);
      break;
    case Phase::Awake:
    case Phase::Patient:
      if (world.player.position.x <= wayLeft || world.player.position.x >= wayRight || world.player.position.y >= wayBottom) break;
      if (coma.phase == Phase::Awake) {
        coma.phase = Phase::Patient;
        world.state.startNoise(10);
      }
      if (world.player.position.y >= bedside) break;
      coma.phase = Phase::Bursting;
      coma.frame = 1;
      world.player.velocity = {0, 0};
      break;
    case Phase::Bursting:
      coma.frame += burstSpeed;
      if (coma.frame < static_cast<f32>(art_->burst.size())) break;
      coma.phase = Phase::Dead;
      // The first picture of the animation is the body. The source removes the player and never shows it.
      coma.frame = 0;
      coma.wait = silence;
      world.state.startNoise(10);
      break;
    case Phase::Dead:
      if (--coma.wait <= 0) world.state.story->over = true;
      break;
  }
}

void ComaScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& speaker = art_->speaker;
  appendWithShadow(draws, speaker[static_cast<usize>(facts.state.effects.ticks) % speaker.size()]);
  auto body = facts.room.deathFrames[4].front();
  // The room of the dream has three more rows of tiles at the top.
  constexpr glm::vec2 shift{0, 80};
  auto fallen = facts.state.fallen.value_or(Fallen{});
  if (facts.state.fallen) fallen.position += shift;
  body.position = fallen.position;
  body.rotation = fallen.angle;
  body.scale.y = fallen.side;
  appendWithShadow(draws, std::move(body));
}

std::optional<PlayerPose> ComaScene::playerPose(const SceneFacts& facts) const {
  if (!coma.patient()) return std::nullopt;
  const auto& player = facts.player;
  PlayerPose pose;
  if (coma.phase != ComaState::Phase::Dead) pose.light = 0.0F;
  pose.lightDepth = art_->walk.front().depth;
  if (!coma.ends()) pose.parts.push_back({.sprite = &art_->legs[static_cast<usize>(player.stride) % art_->legs.size()], .direction = player.strideDirection});
  const auto& frames = coma.ends() ? art_->burst : art_->walk;
  pose.parts.push_back({.sprite = &frames[static_cast<usize>(coma.ends() ? coma.frame : player.stride * 0.5F) % frames.size()], .direction = player.facing});
  return pose;
}

}
