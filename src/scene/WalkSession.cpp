#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {

WalkSession::WalkSession(const WalkRoom& room, glm::vec2 spawn)
    : room_(&room), position_(spawn), camera_{spawn} {}

float WalkSession::sweep(float distance, bool horizontal) const {
  if (distance == 0) return 0;
  const auto& mask = room_->playerMask;
  const float center = horizontal ? position_.x : position_.y;
  const float crossCenter = horizontal ? position_.y : position_.x;
  const float front = center + (horizontal ? mask.right : mask.bottom);
  const float back = center + (horizontal ? mask.left : mask.top);
  const float crossMin = crossCenter + (horizontal ? mask.top : mask.left);
  const float crossMax = crossCenter + (horizontal ? mask.bottom : mask.right);
  const float limit = static_cast<float>(horizontal ? room_->scenery.camera.width : room_->scenery.camera.height);
  distance = std::clamp(distance, -back, limit - front);

  for (const auto& box : room_->obstacles) {
    const float obstacleCrossMin = horizontal ? box.top : box.left;
    const float obstacleCrossMax = horizontal ? box.bottom : box.right;
    if (obstacleCrossMin >= crossMax || obstacleCrossMax <= crossMin) continue;
    const float near = horizontal ? box.left : box.top;
    const float far = horizontal ? box.right : box.bottom;
    if (distance > 0 && front <= near) distance = std::min(distance, near - front);
    if (distance < 0 && back >= far) distance = std::max(distance, far - back);
  }
  return distance;
}

void WalkSession::step(const WalkInput& input) {
  constexpr float walkSpeed = 3.0F;
  constexpr float acceleration = 0.5F;
  auto direction = input.movement;
  if (glm::length(direction) > 1) direction = glm::normalize(direction);
  velocity_ += glm::clamp(direction * walkSpeed - velocity_, -acceleration, acceleration);

  const float dx = sweep(velocity_.x, true);
  position_.x += dx;
  if (dx != velocity_.x) velocity_.x = 0;
  const float dy = sweep(velocity_.y, false);
  position_.y += dy;
  if (dy != velocity_.y) velocity_.y = 0;
  const float travel = glm::length(glm::vec2(dx, dy));
  if (travel > 0) strideDirection_ = glm::degrees(std::atan2(-dy, dx));
  stride_ = travel > 0 ? std::fmod(stride_ + travel * 0.12F, static_cast<float>(room_->legs.size())) : 0;

  auto aim = input.look.value_or(direction);
  if (glm::length(aim) > 0.5F) {
    if (input.look) {
      const auto radians = glm::radians(camera_.angle);
      const auto c = std::cos(radians);
      const auto s = std::sin(radians);
      aim = glm::mat2(c, -s, s, c) * aim;
    }
    facing_ = glm::degrees(std::atan2(-aim.y, aim.x));
  }

  // Use the GMX camera's look-ahead distance and per-step easing.
  const auto facing = glm::radians(facing_);
  const auto lookAhead = input.lookFurther && input.look ? aim : 24.0F * glm::vec2(std::cos(facing), -std::sin(facing));
  camera_.center = glm::mix(camera_.center, position_ + lookAhead, 0.1F);
  const auto offset = position_ - glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F;
  camera_.angle = glm::length(offset) * std::sin(2 * std::atan2(offset.y, offset.x)) / 160;
}

const RoomExit* WalkSession::nearbyExit() const {
  for (const auto& exit : room_->exits) {
    if (glm::distance(position_, exit.position) <= exit.reach) return &exit;
  }
  return nullptr;
}

std::size_t WalkSession::bodyFrame() const {
  return static_cast<std::size_t>(stride_ * 0.5F) % room_->body.size();
}

std::size_t WalkSession::legsFrame() const {
  return static_cast<std::size_t>(stride_);
}

}
