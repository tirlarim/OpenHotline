#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Texts.hpp"

#include <glm/trigonometric.hpp>

#include <cmath>

namespace oh {

void WalkSession::alleyHolds(SceneHold& hold) const {
  if (player_.vomitFrame) hold.locked = hold.keepsFacing = hold.cameraStops = true;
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
  if (!room_->dumpster || state_.alley || !player_.inventory.briefcase) return false;
  const auto& dumpster = *room_->dumpster;
  const auto bin = dumpster.frames.front().position;
  const auto probe = player_.position + 12.0F * directionVector(player_.facing);
  // objDumpster checks the player's forward mask from the left side of the opening.
  if (player_.position.x >= bin.x + 40 || !overlaps(collisionShape(room_->playerMask, probe), dumpster.bounds)) {
    return false;
  }

  player_.inventory = {};
  player_.velocity = {0, 0};
  player_.attacking = false;
  player_.facing = directionOf(bin + glm::vec2(20, 12) - player_.position);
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
  if (talked && !conversation_->talking()) player_.reload = 20;
  if (conversation_->finished()) conversation_.reset();
}

void WalkSession::stepSickness() {
  constexpr f32 frameSpeed = 0.2F;
  constexpr f32 soundFrame = 25;
  if (player_.sicknessDelay && --*player_.sicknessDelay <= 0) {
    player_.sicknessDelay.reset();
    // A player who already stands at the car gets away with it.
    const auto& car = room_->car;
    if (!car || !overlaps(collisionShape(room_->playerMask, player_.position), car->boardingBounds)) {
      player_.vomitFrame = 0.0F;
      // objPVomit leaves a new player with empty hands.
      player_.inventory = {};
    }
  }
  if (!player_.vomitFrame) return;
  auto& frame = *player_.vomitFrame;
  if (frame <= soundFrame && frame + frameSpeed > soundFrame) state_.sounds.push_back(Sound::Vomit);
  frame += frameSpeed;
  if (frame < static_cast<f32>(room_->dumpster->vomitFrames.size() - 1)) return;
  addVomit(state_.effects, player_.position, player_.facing);
  player_.vomitFrame.reset();
  player_.masked = false;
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
