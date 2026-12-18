#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace openhotline {

WalkSession::WalkSession(const WalkRoom& room, glm::vec2 spawn, std::vector<DoorState> doors)
    : room_(&room), doors_(std::move(doors)), position_(spawn), camera_{spawn} {
  if (doors_.empty()) {
    for (const auto& door : room.doors) doors_.push_back({door.draw.rotation});
  } else if (doors_.size() != room.doors.size()) {
    throw std::runtime_error("Saved doors do not match the room");
  }
}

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

bool WalkSession::placeFree(glm::vec2 position) const {
  const auto& mask = room_->playerMask;
  const auto left = position.x + mask.left;
  const auto top = position.y + mask.top;
  const auto right = position.x + mask.right;
  const auto bottom = position.y + mask.bottom;
  if (left < 0 || top < 0 || right > static_cast<float>(room_->scenery.camera.width) ||
      bottom > static_cast<float>(room_->scenery.camera.height)) return false;
  return std::ranges::none_of(room_->obstacles, [&](const auto& box) {
    return left < box.right && right > box.left && top < box.bottom && bottom > box.top;
  });
}

void WalkSession::moveAxis(bool horizontal, float walkSpeed) {
  auto& velocity = horizontal ? velocity_.x : velocity_.y;
  const auto otherVelocity = horizontal ? velocity_.y : velocity_.x;
  auto& coordinate = horizontal ? position_.x : position_.y;
  const auto movement = sweep(velocity, horizontal);
  if (movement == velocity) {
    coordinate += movement;
    return;
  }

  // scrPlayerMoveKeyboard tries an 8-pixel side offset at a wall or doorway before stopping.
  if (otherVelocity == 0) {
    for (const auto side : {-1.0F, 1.0F}) {
      auto target = position_;
      if (horizontal) target += glm::vec2(velocity, side * 8);
      else target += glm::vec2(side * 8, velocity);
      const auto nudge = side * walkSpeed;
      if (placeFree(target) && sweep(nudge, !horizontal) == nudge) {
        auto& crossCoordinate = horizontal ? position_.y : position_.x;
        crossCoordinate += nudge;
        return;
      }
    }
  }
  coordinate += movement;
  velocity = 0;
}

void WalkSession::step(const WalkInput& input) {
  for (std::size_t index = 0; index < doors_.size(); ++index) {
    doors_[index].step(room_->doors[index], room_->furniture);
  }

  constexpr float walkSpeed = 3.0F;
  constexpr float acceleration = 0.5F;
  auto direction = input.movement;
  if (glm::length(direction) > 1) direction = glm::normalize(direction);
  velocity_ += glm::clamp(direction * walkSpeed - velocity_, -acceleration, acceleration);

  const auto previousPosition = position_;
  moveAxis(true, walkSpeed);
  moveAxis(false, walkSpeed);
  for (std::size_t index = 0; index < doors_.size(); ++index) {
    doors_[index].contactPlayer(room_->doors[index], position_, room_->playerMask);
  }
  const auto movement = position_ - previousPosition;
  const float travel = glm::length(movement);
  if (travel > 0) strideDirection_ = glm::degrees(std::atan2(-movement.y, movement.x));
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
