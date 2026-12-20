#include "Hideout.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Hud.hpp"
#include "Mission.hpp"
#include "Player.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "WalkRoom.hpp"

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

// With a shadow, at any place.
void appendFigure(std::vector<SpriteDraw>& draws, SpriteDraw pose, glm::vec2 position, f32 direction) {
  pose.position = position;
  pose.rotation = direction;
  auto shade = pose;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(pose));
}

const SpriteDraw& at(const std::vector<SpriteDraw>& frames, f32 frame) {
  return frames[std::min(static_cast<usize>(std::max(0.0F, frame)), frames.size() - 1)];
}

}

xyz::polymorphic<Scene> HideoutArt::start(WalkRoomState&) const {
  auto scene = makeScene<HideoutScene>(*this);
  dynamic_cast<HideoutScene&>(*scene).man.position = position;
  return scene;
}

void HideoutArt::depths(std::vector<i32>& depths) const { depths.push_back(calm.front().depth); }

void HideoutScene::hold(SceneHold& hold, const SceneFacts&) const {
  if (man.phase != HideoutState::Phase::Hidden) hold.armed = false;
  if (man.held()) hold.locked = hold.looks = hold.viewStands = hold.safe = true;
}

void HideoutScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts&) const {
  const auto& frames = man.phase == HideoutState::Phase::Hidden ? art_->shake : man.held() ? art_->held : art_->calm;
  appendFigure(draws, at(frames, man.frame), man.position, man.direction);
}

std::optional<PlayerPose> HideoutScene::playerPose(const SceneFacts&) const {
  // Both of them are in one picture.
  return man.held() ? std::optional(PlayerPose{}) : std::nullopt;
}

Turn HideoutScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) act(world);
  return Turn::Open;
}

// objSushiGuy and objBikerSushi.
void HideoutScene::act(const SceneWorld& world) {
  const auto& art = *art_;
  using Phase = HideoutState::Phase;
  if (man.phase == Phase::Hidden && remainingEnemies(world.state) == 0 && !world.player.shield) world.room.unlockDoors(world.state);
  const auto turn = [&] { man.direction = turnToward(man.direction, directionOf(world.player.position - man.position), 10); };
  switch (man.phase) {
    case Phase::Hidden:
      man.frame = std::fmod(man.frame + 0.15F, static_cast<f32>(art.shake.size()));
      if (world.player.death || world.player.execution || world.player.position.x <= 456 || world.player.position.y <= 352) break;
      man.phase = Phase::Noticed;
      man.frame = 0;
      world.player.attacking = false;
      break;
    case Phase::Noticed:
      man.frame = std::min(3.0F, man.frame + 0.2F);
      turn();
      if (!overlaps(collisionShape(world.room.playerMask, world.player.position), collisionShape(art.mask, man.position))) break;
      man.direction = directionOf(man.position - world.player.position);
      man.position = (man.position + world.player.position) * 0.5F;
      man.phase = Phase::Silence;
      man.wait = 60;
      man.frame = 0;
      world.player.velocity = {0, 0};
      break;
    case Phase::Silence:
    case Phase::Question:
    case Phase::Pause:
    case Phase::Answer:
      man.frame = std::fmod(man.frame + 0.2F, static_cast<f32>(art.held.size()));
      speak(world);
      break;
    case Phase::Over: break;
  }
}

void HideoutScene::speak(const SceneWorld& world) {
  using Phase = HideoutState::Phase;
  if (man.phase == Phase::Silence && --man.wait <= 0) {
    world.talk.say(world.player, {texts().speeches->biker_asks, Face::Biker});
    man.phase = Phase::Question;
  } else if (man.phase == Phase::Question && !world.talk.talking()) {
    man.phase = Phase::Pause;
    man.wait = 30;
  } else if (man.phase == Phase::Pause && --man.wait <= 0) {
    world.talk.say(world.player, {texts().speeches->hideout_man_talks, Face::HideoutMan});
    man.phase = Phase::Answer;
  } else if (man.phase == Phase::Answer && !world.talk.talking()) {
    const auto place = man.position;
    man.position = place + 12.0F * directionVector(man.direction);
    man.direction += 180;
    man.frame = 3;
    man.phase = Phase::Over;
    if (placeFree(world.player, world.players().ground(), place)) world.player.position = place;
    completeMission(world.state, world.hud);
  }
}

}
