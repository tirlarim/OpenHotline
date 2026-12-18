#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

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
  return room_->car && !room_->car->destination.empty() && state_.train && state_.train->cleared;
}

void WalkSession::stepParkedCar() {
  if (!carReady() || executing()) return;
  const auto& car = *room_->car;
  const auto position = car.frames.front().position;
  if (glm::distance(position_, position) < 80.0F) car_.animationSteps = std::min(doorOpen, car_.animationSteps + 1);
  else car_.animationSteps = std::max(0, car_.animationSteps - 1);

  // The solid mask stops movement at its edge. Probe one pixel into the car to detect contact.
  const auto probe = collisionShape(room_->playerMask, position_ + glm::vec2(0, 1));
  if (position_.y >= position.y || !overlaps(probe, car.bounds)) return;
  car_.phase = CarPhase::Boarding;
  velocity_ = {0, 0};
  attacking_ = false;
  secondaryHold_ = 0;
  facing_ = 270;
}

void WalkSession::stepCarRide() {
  if (car_.phase == CarPhase::Departing) {
    ++car_.departureSteps;
    return;
  }

  // The station car faces right. The player approaches its seat from above at 3 pixels per step.
  const auto seat = room_->car->frames.front().position.y;
  if (position_.y < seat) {
    position_.y = std::min(seat, position_.y + 3);
    strideDirection_ = 270;
    stride_ = std::fmod(stride_ + 0.4F, static_cast<float>(room_->legs.size()));
  }
  if (car_.animationSteps < doorOpen) ++car_.animationSteps;
  if (position_.y > seat - 8) {
    if (car_.animationSteps == lastFrameStep) car_.phase = CarPhase::Departing;
    else ++car_.animationSteps;
  }
  camera_.center = glm::mix(camera_.center, position_ + glm::vec2(0, 24), 0.1F);
}

void WalkSession::appendCarDraws(std::vector<SpriteDraw>& draws) const {
  if (!room_->car) return;
  const auto& car = *room_->car;
  auto bottom = car.bottom;
  auto top = car.frames[car_.frame()];
  // The GMX headlights precede the fade. Roll the car forward as the screen fades out.
  const float steps = static_cast<float>(car_.departureSteps);
  const float distance = 0.35F * steps * steps;
  bottom.position.x += distance;
  top.position.x += distance;
  draws.push_back(std::move(bottom));
  draws.push_back(std::move(top));
}

}
