#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {
namespace {

// objPlayerCarEnter advances the sprite by 0.2 frames per step.
constexpr int stepsPerFrame = 5;
constexpr int doorOpen = 2 * stepsPerFrame;
constexpr int lastFrameStep = 12 * stepsPerFrame;

}

std::size_t CarState::frame() const {
  return static_cast<std::size_t>(animationSteps / stepsPerFrame);
}

bool WalkSession::carReady() const {
  return room_->car && !room_->car->destination.empty() &&
         ((state_.train && state_.train->cleared) || alleyCleared());
}

void WalkSession::stepParkedCar() {
  if (!carReady() || executing()) return;
  const auto& car = *room_->car;
  const auto position = car.frames.front().position;
  if (glm::distance(position_, position) < 80.0F) car_.animationSteps = std::min(doorOpen, car_.animationSteps + 1);
  else car_.animationSteps = std::max(0, car_.animationSteps - 1);

  // rmAlley's car is rotated 180 degrees. Its boarding edge lies at the room boundary.
  const auto direction = car.boardingDirection;
  const auto probe = collisionShape(room_->playerMask, position_ + direction);
  if (glm::dot(position_ - position, direction) >= 0 || !overlaps(probe, car.boardingBounds)) return;
  car_.phase = CarPhase::Boarding;
  velocity_ = {0, 0};
  attacking_ = false;
  secondaryHold_ = 0;
  facing_ = std::fmod(glm::degrees(std::atan2(-direction.y, direction.x)) + 360.0F, 360.0F);
}

void WalkSession::stepCarRide() {
  if (car_.phase == CarPhase::Departing) {
    ++car_.departureSteps;
    return;
  }

  const auto& car = *room_->car;
  const auto direction = car.boardingDirection;
  const auto seat = car.frames.front().position;
  const auto distance = glm::dot(seat - position_, direction);
  if (distance > 0) {
    position_ += direction * std::min(distance, 3.0F);
    strideDirection_ = facing_;
    stride_ = std::fmod(stride_ + 0.4F, static_cast<float>(room_->legs.size()));
  }
  if (car_.animationSteps < doorOpen) ++car_.animationSteps;
  if (glm::dot(seat - position_, direction) < 8) {
    if (car_.animationSteps == lastFrameStep) car_.phase = CarPhase::Departing;
    else ++car_.animationSteps;
  }
  camera_.center = glm::mix(camera_.center, position_ + direction * 24.0F, 0.1F);
}

void WalkSession::appendCarDraws(std::vector<SpriteDraw>& draws) const {
  if (!room_->car) return;
  const auto& car = *room_->car;
  auto bottom = car.bottom;
  auto top = car.frames[car_.frame()];
  // The GMX headlights precede the fade. Roll the car forward as the screen fades out.
  const float steps = static_cast<float>(car_.departureSteps);
  const float distance = 0.35F * steps * steps;
  const auto offset = distance * glm::vec2(car.boardingDirection.y, -car.boardingDirection.x);
  bottom.position += offset;
  top.position += offset;
  draws.push_back(std::move(bottom));
  draws.push_back(std::move(top));
}

}
