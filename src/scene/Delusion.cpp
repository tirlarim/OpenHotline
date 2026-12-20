#include "Delusion.hpp"

#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr f32 struggleSpeed = 0.25F;
constexpr f32 strangerSpeed = 0.15F;
constexpr i32 vanishingNoise = 10;

}

void WalkSession::stepDelusion(bool acts) {
  using Phase = DelusionState::Phase;
  auto& delusion = *state_.delusion;
  const auto frames = static_cast<f32>(room_->delusion->corpse.size());
  if (delusion.phase == Phase::Gurgle) delusion.frame = std::fmod(delusion.frame + struggleSpeed, frames);
  // He lies still after his last movement.
  if (delusion.phase == Phase::Denial && delusion.frame > 0) {
    delusion.frame += struggleSpeed;
    if (delusion.frame >= frames) delusion.frame = 0;
  }

  const auto next = [&](Phase phase, const std::vector<std::string>& pages, Face face) {
    delusion.phase = phase;
    talk_.say(player_, {pages, face});
  };
  const auto& words = *texts().speeches;
  const bool atCounter = acts && !talk_.conversation && overlaps(collisionShape(room_->playerMask, player_.position), room_->shop->counter);
  switch (delusion.phase) {
    case Phase::Silence:
      if (!atCounter) break;
      state_.story->greeted = true;
      next(Phase::Warning, words.clerk_warns, Face::Clerk);
      break;
    case Phase::Warning:
      if (!talking()) next(Phase::Gurgle, words.biker_gurgles, Face::BikerDying);
      break;
    case Phase::Gurgle:
      if (!talking()) next(Phase::Denial, words.clerk_denies, Face::Clerk);
      break;
    case Phase::Denial:
      if (talking()) break;
      delusion.phase = Phase::Vanished;
      room_->updateGeometry(state_);
      state_.startNoise(vanishingNoise);
      break;
    case Phase::Vanished:
      if (atCounter) next(Phase::Farewell, words.clerk_forgets, Face::Clerk);
      break;
    case Phase::Farewell:
      if (chance(state_.effects, 140)) state_.startNoise(std::uniform_int_distribution<i32>(2, 9)(state_.effects.random));
      break;
  }
}

void WalkSession::appendDelusionDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.delusion) return;
  const auto& art = *room_->delusion;
  if (state_.delusion->vanished()) {
    draws.push_back(art.stranger[static_cast<usize>(static_cast<f32>(state_.effects.ticks) * strangerSpeed) % art.stranger.size()]);
  } else {
    draws.push_back(art.corpse[static_cast<usize>(state_.delusion->frame) % art.corpse.size()]);
  }
}

}
