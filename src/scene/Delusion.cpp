#include "Delusion.hpp"

#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {
namespace {

constexpr f32 struggleSpeed = 0.25F;
constexpr f32 strangerSpeed = 0.15F;
constexpr i32 vanishingNoise = 10;

}

void WalkSession::stepNoise() {
  if (state_.delusion && state_.delusion->noise > 0) --state_.delusion->noise;
}

void WalkSession::startNoise(i32 steps) {
  auto& noise = state_.delusion->noise;
  if (noise == 0) state_.sounds.push_back(Sound::Noise);
  noise = std::max(noise, steps);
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
    say({pages, face});
  };
  const auto& words = *texts().speeches;
  const bool atCounter = acts && !conversation_ && overlaps(collisionShape(room_->playerMask, position_), room_->shop->counter);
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
      startNoise(vanishingNoise);
      break;
    case Phase::Vanished:
      if (atCounter) next(Phase::Farewell, words.clerk_forgets, Face::Clerk);
      break;
    case Phase::Farewell:
      if (chance(state_.effects, 140)) startNoise(std::uniform_int_distribution<i32>(2, 9)(state_.effects.random));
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

void WalkSession::appendNoise(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
  if (!noisy()) return;
  const auto& frames = room_->delusion->noise;
  const auto& picture = frames[static_cast<usize>(state_.effects.ticks / 2) % frames.size()];
  const glm::vec2 size{picture.source.width, picture.source.height};
  for (f32 y = 0; y < viewSize.y; y += size.y) {
    for (f32 x = 0; x < viewSize.x; x += size.x) {
      auto& tile = draws.emplace_back(picture);
      // Only the part inside of the view.
      const auto part = glm::min(size, glm::ceil(viewSize) - glm::vec2(x, y));
      tile.source = {0, 0, static_cast<i32>(part.x), static_cast<i32>(part.y)};
      tile.position = {x, y};
    }
  }
  // objEffectorHouse paints the black bars again, but not the words.
  if (conversation_) conversation_->appendBars(draws, viewSize);
}

}
