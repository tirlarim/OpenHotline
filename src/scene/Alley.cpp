#include "WalkSession.hpp"

#include <glm/trigonometric.hpp>

#include <cmath>

namespace openhotline {

bool WalkSession::tryDepositBriefcase() {
  if (!room_->dumpster || state_.alley || !inventory_.briefcase) return false;
  const auto& dumpster = *room_->dumpster;
  const auto bin = dumpster.frames.front().position;
  const auto angle = glm::radians(facing_);
  const auto probe = position_ + 12.0F * glm::vec2(std::cos(angle), -std::sin(angle));
  // objDumpster checks the player's forward mask from the left side of the opening.
  if (position_.x >= bin.x + 40 || !overlaps(collisionShape(room_->playerMask, probe), dumpster.bounds)) {
    return false;
  }

  inventory_ = {};
  velocity_ = {0, 0};
  attacking_ = false;
  const auto aim = bin + glm::vec2(20, 12) - position_;
  facing_ = glm::degrees(std::atan2(-aim.y, aim.x));
  state_.alley.emplace();
  state_.enemies.push_back(spawnEnemy({EnemyKind::Hobo, {52, 304}, std::nullopt}, state_.random));
  return true;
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
