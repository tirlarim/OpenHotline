#include "Elevator.hpp"

#include "Angles.hpp"
#include "Palette.hpp"
#include "PlayerMovement.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>

#include <algorithm>

namespace oh {

bool WalkSession::elevatorsRun() const {
  // The player goes to his car after the mission, so the elevators on that floor only let him out.
  // Nobody runs away from the van either.
  if (state_.balcony) return false;
  if (state_.hall) return state_.hall->phase == HallPhase::Armed;
  // The biker does not leave before his fight is over.
  if (state_.phoneRaid && state_.phoneRaid->phase != PhoneRaidPhase::Open) return false;
  // The files of the police have to come along.
  return remainingEnemies() == 0 && !(state_.prison && !state_.prison->filesTaken) && !((room_->car || room_->bike) && missionDone()) && !state_.van && !(state_.biker && state_.biker->phase != BikerPhase::Dead);
}

void WalkSession::stepElevators() {
  constexpr i32 boardingWait = 30;
  constexpr f32 pull = 2;
  const auto shape = collisionShape(room_->playerMask, player_.position);
  for (usize index = 0; index < room_->elevators.size(); ++index) {
    const auto& elevator = room_->elevators[index];
    auto& state = state_.elevators[index];
    const bool wasOpen = state.open();
    const auto open = [&](f32 speed) { state.frame = std::min(ElevatorState::openFrame, state.frame + speed); };
    // It waits for a player who has somebody in his arms, as the stairs do. He cannot take him to another floor.
    if (dead() || player_.shield || executing() || !overlaps(shape, elevator.inside)) {
      state.wait = std::max(state.wait, boardingWait);
      if (elevatorsRun()) open(0.2F);
    } else if (elevatorsRun()) {
      // The cabin takes the player to its middle before the door closes.
      const auto target = player_.position + glm::clamp(elevator.floor.position - player_.position, -pull, pull);
      if (placeFree(player_, ground(), target)) player_.position = target;
      if (state.wait > 0) {
        --state.wait;
      } else {
        state.frame = std::max(0.0F, state.frame - 0.5F);
        ride_ = index;
      }
    } else if (state.wait > 0) {
      // The door does not open while the chief of the police speaks. The source opens it, and then the player can be shot while he listens.
      if (!talking()) --state.wait;
    } else {
      open(0.5F);
    }
    if (state.open() != wasOpen) room_->updateGeometry(state_);
  }
}

void WalkSession::appendElevatorDraws(std::vector<SpriteDraw>& draws) const {
  // Nothing in the hospital shows the patient the way to the elevator.
  const bool runs = elevatorsRun() && !dead() && !ride_ && !state_.hospital;
  for (usize index = 0; index < room_->elevators.size(); ++index) {
    const auto& elevator = room_->elevators[index];
    draws.push_back(elevator.floor);
    const auto& cabin = elevator.cabin[static_cast<usize>(state_.elevators[index].frame)];
    auto shade = cabin;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(cabin);
    if (!runs) continue;
    auto arrow = elevator.arrow;
    arrow.position += 3 * gm::cosine(static_cast<f32>(state_.effects.ticks) * 8) * directionVector(arrow.rotation - 90);
    draws.push_back(std::move(arrow));
  }
}

}
