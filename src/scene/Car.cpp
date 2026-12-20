#include "WalkSession.hpp"

#include "Angles.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

// objPlayerCarEnter advances the sprite by 0.2 frames per step.
constexpr i32 stepsPerFrame = 5;
constexpr i32 doorOpen = 2 * stepsPerFrame;
constexpr i32 lastFrameStep = 12 * stepsPerFrame;
constexpr i32 engineStep = 7 * stepsPerFrame + 1;

}

usize CarState::frame() const {
  return static_cast<usize>(animationSteps / stepsPerFrame);
}

bool WalkSession::carReady() const {
  // The player hears the two men at the pentagram to the end, and their picture leaves the view. In the source he can drive
  // away below the banner.
  if (state_.ritual && (!state_.ritual->over() || conversation_)) return false;
  return room_->car && !room_->car->destination.empty() &&
         ((state_.train && state_.train->cleared) || alleyCleared() || (inHomeHall(room_->id) && inventory_.order) ||
          (inEntrance(room_->id) && (room_->producer ? carriesGirl() : missionDone())) || inShop(room_->id));
}

void WalkSession::carHolds(SceneHold& hold) const {
  if (car_.phase != CarPhase::Parked) hold.safe = hold.keepsFacing = hold.hidesCrosshair = true;
}

bool WalkSession::stepDeparture() {
  if (car_.phase == CarPhase::Parked) return false;
  stepCarRide();
  // The police do not stop to shoot at the car.
  stepRaid();
  return true;
}

void WalkSession::stepParkedCar() {
  if (room_->bike) {
    stepBike();
    return;
  }
  if (!carReady() || executing() || shield_) return;
  const auto& car = *room_->car;
  const auto position = car.frames.front().position;
  const bool near = glm::distance(position_, position) < 80.0F;
  if (near && car_.animationSteps == 0) state_.sounds.push_back(Sound::CarOpen);
  if (!near && car_.animationSteps == 1) state_.sounds.push_back(Sound::CarClose);
  car_.animationSteps = std::clamp(car_.animationSteps + (near ? 1 : -1), 0, doorOpen);

  const auto direction = car.boardingDirection;
  if (!overlaps(collisionShape(room_->playerMask, position_), car.doorway)) return;
  car_.phase = CarPhase::Boarding;
  velocity_ = {0, 0};
  attacking_ = false;
  secondaryHold_ = 0;
  facing_ = std::fmod(directionOf(direction) + 360.0F, 360.0F);
}

void WalkSession::stepCarRide() {
  if (room_->bike) {
    stepBikeRide();
    return;
  }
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
    stride_ = std::fmod(stride_ + 0.4F, static_cast<f32>(room_->legs.size()));
  }
  if (car_.animationSteps < doorOpen) ++car_.animationSteps;
  if (glm::dot(seat - position_, direction) < 8) {
    if (car_.animationSteps == doorOpen) state_.sounds.push_back(Sound::CarClose);
    if (car_.animationSteps == engineStep) state_.sounds.push_back(Sound::CarEngine);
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
  const f32 distance = 0.35F * car_.departureSteps * car_.departureSteps;
  const auto offset = distance * glm::vec2(car.boardingDirection.y, -car.boardingDirection.x);
  bottom.position += offset;
  top.position += offset;
  draws.push_back(std::move(bottom));
  draws.push_back(std::move(top));
}

}
