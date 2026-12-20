#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Texts.hpp"

#include <glm/trigonometric.hpp>

#include <cmath>

namespace oh {

void WalkSession::alleyHolds(SceneHold& hold) const {
  if (vomitFrame_) hold.locked = hold.keepsFacing = hold.cameraStops = true;
  if (!state_.alley) return;
  if (depositingBriefcase()) hold.keepsFacing = true;
  if (state_.alley->deposits || depositingBriefcase()) hold.locked = hold.blind = hold.viewFixed = hold.enemiesWait = true;
}

void WalkSession::stepDumpster() {
  if (!state_.alley) return;
  state_.alley->deposits = depositingBriefcase();
  if (state_.alley->lidFrame() < 3) ++state_.alley->ticks;
}

bool WalkSession::tryDepositBriefcase() {
  if (!room_->dumpster || state_.alley || !inventory_.briefcase) return false;
  const auto& dumpster = *room_->dumpster;
  const auto bin = dumpster.frames.front().position;
  const auto probe = position_ + 12.0F * directionVector(facing_);
  // objDumpster checks the player's forward mask from the left side of the opening.
  if (position_.x >= bin.x + 40 || !overlaps(collisionShape(room_->playerMask, probe), dumpster.bounds)) {
    return false;
  }

  inventory_ = {};
  velocity_ = {0, 0};
  attacking_ = false;
  facing_ = directionOf(bin + glm::vec2(20, 12) - position_);
  state_.alley.emplace();
  state_.enemies.push_back(spawnEnemy({EnemyKind::Hobo, {52, 304}, std::nullopt}, state_.random));
  sayAsBoss(BossTalk::Hobo, {texts().speeches->alley_hobo, Face::Hobo});
  return true;
}

void WalkSession::stepConversation(const WalkInput& input) {
  if (!conversation_) return;
  const bool talked = conversation_->talking();
  conversation_->step(input.attackPressed || input.executePressed, input.secondaryHeld);
  // objHobo creates a new player, who cannot attack at once. The last click is not a punch.
  if (talked && !conversation_->talking()) reload_ = 20;
  if (conversation_->finished()) conversation_.reset();
}

void WalkSession::stepSickness() {
  constexpr f32 frameSpeed = 0.2F;
  constexpr f32 soundFrame = 25;
  if (sicknessDelay_ && --*sicknessDelay_ <= 0) {
    sicknessDelay_.reset();
    // A player who already stands at the car gets away with it.
    const auto& car = room_->car;
    if (!car || !overlaps(collisionShape(room_->playerMask, position_), car->boardingBounds)) {
      vomitFrame_ = 0.0F;
      // objPVomit leaves a new player with empty hands.
      inventory_ = {};
    }
  }
  if (!vomitFrame_) return;
  auto& frame = *vomitFrame_;
  if (frame <= soundFrame && frame + frameSpeed > soundFrame) state_.sounds.push_back(Sound::Vomit);
  frame += frameSpeed;
  if (frame < static_cast<f32>(room_->dumpster->vomitFrames.size() - 1)) return;
  addVomit(state_.effects, position_, facing_);
  vomitFrame_.reset();
  masked_ = false;
}

void WalkSession::appendDumpsterDraws(std::vector<SpriteDraw>& draws) const {
  if (!room_->dumpster) return;
  const auto& dumpster = *room_->dumpster;
  const auto& pose = dumpster.frames[state_.alley ? state_.alley->lidFrame() : 0];
  auto shadow = pose;
  shadow.position += glm::vec2(2, 3);
  shadow.color = 0x80000000;
  draws.push_back(std::move(shadow));
  draws.push_back(pose);
  if (!state_.alley) {
    auto arrow = dumpster.arrow;
    arrow.position.y += 3.0F * std::cos(glm::radians(arrowPhase_));
    draws.push_back(std::move(arrow));
  }
}

}
