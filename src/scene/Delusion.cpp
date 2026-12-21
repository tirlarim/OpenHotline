#include "Delusion.hpp"
#include "Effects.hpp"
#include "Player.hpp"
#include "Room.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include <cmath>

namespace oh {
namespace {

constexpr f32 struggleSpeed = 0.25F;
constexpr f32 strangerSpeed = 0.15F;
constexpr i32 vanishingNoise = 10;

}

xyz::polymorphic<Scene> DelusionArt::start(RoomState&) const { return makeScene<DelusionScene>(*this); }

void DelusionScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  // The clerk talks to a player in the picture.
  if (delusion.phase == DelusionState::Phase::Gurgle) hold.camera.speaker = art_->corpse.front().position;
  if (delusion.phase == DelusionState::Phase::Silence && !facts.talk.conversation &&
      overlaps(collisionShape(facts.room.playerMask, facts.player.position), art_->counter)) {
    hold.picture.use = UseAction::Talk;
  }
}

void DelusionScene::reshape(RoomShape& shape) const {
  // Nobody runs into a man who is not there yet.
  if (!delusion.vanished()) shape.opened.push_back(art_->strangerBounds);
}

Turn DelusionScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) listen(world);
  return Turn::Open;
}

void DelusionScene::listen(const SceneWorld& world) {
  using Phase = DelusionState::Phase;
  const auto frames = static_cast<f32>(art_->corpse.size());
  if (delusion.phase == Phase::Gurgle) delusion.frame = std::fmod(delusion.frame + struggleSpeed, frames);
  // He lies still after his last movement.
  if (delusion.phase == Phase::Denial && delusion.frame > 0) {
    delusion.frame += struggleSpeed;
    if (delusion.frame >= frames) delusion.frame = 0;
  }

  const auto next = [&](Phase phase, const std::vector<std::string>& pages, Face face) {
    delusion.phase = phase;
    world.talk.say(world.player, {pages, face});
  };
  const auto& words = *texts().speeches;
  const bool atCounter = world.input.acts() && !world.talk.conversation && overlaps(collisionShape(world.room.playerMask, world.player.position), art_->counter);
  switch (delusion.phase) {
    case Phase::Silence:
      if (!atCounter) break;
      next(Phase::Warning, words.clerk_warns, Face::Clerk);
      break;
    case Phase::Warning:
      if (!world.talk.talking()) next(Phase::Gurgle, words.biker_gurgles, Face::BikerDying);
      break;
    case Phase::Gurgle:
      if (!world.talk.talking()) next(Phase::Denial, words.clerk_denies, Face::Clerk);
      break;
    case Phase::Denial:
      if (world.talk.talking()) break;
      delusion.phase = Phase::Vanished;
      world.room.updateGeometry(world.state);
      world.state.startNoise(vanishingNoise);
      break;
    case Phase::Vanished:
      if (atCounter) next(Phase::Farewell, words.clerk_forgets, Face::Clerk);
      break;
    case Phase::Farewell:
      if (chance(world.state.effects, 140)) world.state.startNoise(std::uniform_int_distribution<i32>(2, 9)(world.state.effects.random));
      break;
  }
}

void DelusionScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  if (delusion.vanished()) {
    draws.push_back(art.stranger[static_cast<usize>(static_cast<f32>(facts.state.effects.ticks) * strangerSpeed) % art.stranger.size()]);
  } else {
    draws.push_back(art.corpse[static_cast<usize>(delusion.frame) % art.corpse.size()]);
  }
}

}
