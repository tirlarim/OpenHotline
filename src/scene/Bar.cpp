#include "Bar.hpp"

#include "Effects.hpp"
#include "Mask.hpp"
#include "Player.hpp"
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

xyz::polymorphic<Scene> BarArt::start(WalkRoomState&) const { return makeScene<BarScene>(*this); }

void BarArt::depths(std::vector<i32>& depths) const {
  depths.push_back(shake.front().depth);
  depths.push_back(keeper.front().depth);
}

void BarScene::hold(SceneHold& hold, const SceneFacts&) const {
  // objMCBartender holds the view at him, like objDumpster.
  if (bar.phase != BarState::Phase::Over) hold.locked = hold.looks = hold.viewFixed = hold.viewReturns = true;
}

void BarScene::report(Progress& progress, const WalkRoomState&) const { progress.carReady = bar.phase == BarState::Phase::Over; }

void BarScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts&) const {
  if (const auto& keeper = bar.keeper) appendFigure(draws, at(art_->keeper, keeper->frame), keeper->position, 0);
}

std::optional<PlayerPose> BarScene::playerPose(const SceneFacts&) const {
  if (bar.phase == BarState::Phase::Over) return std::nullopt;
  PlayerPose pose;
  pose.parts.push_back({.sprite = &at(bar.phase <= BarState::Phase::Threat ? art_->shake : art_->push, bar.frame)});
  return pose;
}

Turn BarScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) act(world);
  return Turn::Open;
}

void BarScene::slideKeeper(const SceneWorld& world) {
  auto& keeper = *bar.keeper;
  if (keeper.frame == 0 && keeper.speed < 2) {
    slideMask(world.state.effects, keeper.position + glm::vec2(32, 0), 2.5F, aubreyMask);
    keeper.frame = 1;
  }
  keeper.position.x += keeper.speed;
  keeper.speed = std::max(0.0F, keeper.speed - 0.1F);
  if (keeper.speed <= 0.1F && keeper.frame < 3) keeper.frame = std::min(3.0F, keeper.frame + 0.2F);
  else if (keeper.speed <= 0.1F && !keeper.spoke) {
    keeper.spoke = true;
    world.talk.say(world.player, {texts().speeches->bar_keeper_talks, Face::BarKeeper});
    bar.phase = BarState::Phase::Answer;
  }
}

// objMCBartender and objBartender.
void BarScene::act(const SceneWorld& world) {
  if (bar.phase == BarState::Phase::Over) return;
  if (bar.keeper) slideKeeper(world);
  switch (bar.phase) {
    case BarState::Phase::Silence:
      bar.frame = std::fmod(bar.frame + 0.2F, static_cast<f32>(art_->shake.size()));
      if (--bar.wait > 0) break;
      world.talk.say(world.player, {texts().speeches->biker_wants_out, Face::Biker});
      bar.phase = BarState::Phase::Threat;
      break;
    case BarState::Phase::Threat:
      bar.frame = std::fmod(bar.frame + 0.2F, static_cast<f32>(art_->shake.size()));
      if (world.talk.talking()) break;
      bar.phase = BarState::Phase::Push;
      bar.frame = 0;
      break;
    case BarState::Phase::Push:
      bar.frame = std::min(9.0F, bar.frame + 0.2F);
      if (bar.frame >= 5 && !bar.keeper) bar.keeper = BarState::Keeper{.position = art_->position + glm::vec2(16, 0)};
      break;
    case BarState::Phase::Answer:
      if (!world.talk.talking()) bar.phase = BarState::Phase::Over;
      break;
    case BarState::Phase::Over: break;
  }
}

}
