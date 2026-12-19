#include "WalkSession.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {

void WalkSession::stepBriefcase() {
  if (!state_.briefcase) return;
  auto& item = *state_.briefcase;
  item.phase = std::fmod(item.phase + 4.0F, 360.0F);
  if (item.speed == 0) return;

  // objBriefcase slides with friction 0.1 and stops on solid geometry.
  const auto position = item.position + glm::vec2(item.speed, 0);
  const auto angle = item.angle + item.spin * item.speed * 3.0F;
  const auto shape = collisionShape(room_->briefcaseArt->mask, position, angle);
  const auto bounds = enclosingBox(shape);
  const auto* gate = blockedStairs();
  if (bounds.left < 0 || bounds.right > static_cast<f32>(room_->scenery.camera.width) ||
      bounds.top < 0 || bounds.bottom > static_cast<f32>(room_->scenery.camera.height) ||
      (gate && overlaps(shape, *gate)) ||
      std::ranges::any_of(room_->geometry(state_).obstacles, [&](const auto& box) { return overlaps(shape, box); })) {
    item.speed = 0;
    return;
  }
  item.position = position;
  item.angle = angle;
  item.speed = std::max(0.0F, item.speed - 0.1F);
}

void WalkSession::pickUpBriefcase() {
  if (inventory_.briefcase || !state_.briefcase) return;
  const auto& item = *state_.briefcase;
  const auto shape = collisionShape(room_->briefcaseArt->mask, item.position, item.angle);
  if (!overlaps(shape, collisionShape(room_->playerMask, position_))) return;

  // objBriefcase picks up on the right mouse press and releases any held weapon at the player.
  if (inventory_.weapon != WeaponKind::None) {
    const auto direction = std::uniform_real_distribution<f32>(0, 360)(state_.random);
    const auto speed = std::uniform_real_distribution<f32>(2, 3)(state_.random);
    state_.weapons.push_back(spawnWeaponDrop(inventory_.weapon, position_, direction, speed, inventory_.ammo, state_.random));
  }
  inventory_ = {.briefcase = true};
  state_.briefcase.reset();
  startTrainShake(state_.effects);
  hud_.showStageClear();
  attacking_ = false;
  secondaryHold_ = 0;
}

void WalkSession::appendBriefcaseDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.briefcase) return;
  const auto& item = *state_.briefcase;
  auto pose = room_->briefcaseArt->item;
  pose.position = item.position;
  pose.rotation = item.angle;
  auto shadow = pose;
  shadow.color = 0x80000000;
  draws.push_back(std::move(shadow));
  const auto radians = glm::radians(item.phase);
  pose.position += glm::vec2(std::cos(radians), -std::sin(radians)) - glm::vec2(1, 1);
  draws.push_back(std::move(pose));
  if (remainingEnemies() == 0) {
    auto arrow = room_->briefcaseArt->arrow;
    arrow.position = item.position - glm::vec2(0, 12 + 4 * std::sin(radians * 2));
    draws.push_back(std::move(arrow));
  }
}

}
