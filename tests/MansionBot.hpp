#pragma once

#include "MissionBot.hpp"

namespace oh::test {

// Plays the hall and the balcony of the mansion like a person. Unless told otherwise, nothing hurts him.
class MansionBot {
public:
  explicit MansionBot(WalkRun& run, bool mortal = false) : run_(run), mortal_(mortal) {}

  const HallState& hall() const { return *run_.player().state().hall; }

  // Plays until the hall has this phase or the player dies.
  bool playTo(HallPhase phase, i32 steps = 12'000) {
    for (i32 tick = 0; tick < steps && run_.player().state().hall; ++tick) {
      if (hall().phase == phase) return true;
      if (run_.player().dead()) return false;
      step();
    }
    return false;
  }

  void step() {
    run_.setInvulnerable(!mortal_);
    run_.step(think());
    ++tick_;
  }

private:
  glm::vec2 toward(glm::vec2 target) const {
    const auto& player = run_.player();
    const auto path = run_.room().geometry(player.state()).navigation.path(player.position(), target);
    return (path.empty() ? target : path.front()) - player.position();
  }

  // Walks to a weapon of this kind and takes it.
  void take(WalkInput& input, WeaponKind kind) const {
    const auto& player = run_.player();
    const WeaponDrop* nearest = nullptr;
    for (const auto& weapon : player.state().weapons) {
      if (weapon.kind != kind || weapon.speed > 0) continue;
      if (!nearest || glm::distance(weapon.position, player.position()) < glm::distance(nearest->position, player.position())) nearest = &weapon;
    }
    if (!nearest) return;
    if (glm::distance(nearest->position, player.position()) < 28) (tick_ % 2 ? input.secondaryHeld : input.secondaryReleased) = true;
    else input.movement = toward(nearest->position);
  }

  WalkInput think() const {
    const auto& player = run_.player();
    WalkInput input;
    if (player.talking()) {
      input.attackPressed = tick_ % 12 == 0;
      return input;
    }
    const auto& state = hall();
    const auto aim = [&](glm::vec2 target) { input.look = target - player.position(); };
    const auto weapon = player.inventory().weapon;
    switch (state.phase) {
      case HallPhase::Entry: input.movement = {0, -1}; break;
      case HallPhase::Panthers: {
        if (weapon != WeaponKind::Trophy) {
          take(input, WeaponKind::Trophy);
          break;
        }
        const auto panther = std::ranges::find_if(state.panthers, [](const Panther& cat) { return cat.pose != PantherPose::Dead; });
        if (panther == state.panthers.end()) {
          // Nobody hides from the bodyguard, so he waits for her in the open.
          input.movement = toward({224, 330});
          break;
        }
        aim(panther->position);
        const auto distance = glm::distance(panther->position, player.position());
        input.attackHeld = panther->awake && distance < 60 && panther->pose != PantherPose::StrikeBack;
        // It strikes back, so he steps aside.
        if (panther->pose == PantherPose::StrikeBack && distance < 60) input.movement = player.position() - panther->position;
        else if (panther->awake && panther->pose == PantherPose::Sit) input.movement = toward(panther->position);
        break;
      }
      case HallPhase::Bodyguard:
        if (state.guard.pose == GuardPose::Down) {
          input.movement = toward(state.guard.position);
          break;
        }
        aim(state.guard.position);
        if (weapon != WeaponKind::Trophy) take(input, WeaponKind::Trophy);
        else if (state.guard.wait == 0 && glm::distance(state.guard.position, player.position()) < 110) (tick_ % 2 ? input.secondaryHeld : input.secondaryReleased) = true;
        else if (!mortal_) input.movement = toward(state.guard.position);
        break;
      case HallPhase::Crawl: input.movement = toward(state.guard.position); break;
      case HallPhase::Bash: input.attackPressed = tick_ % 20 == 0; break;
      case HallPhase::Boss:
        aim(state.boss);
        if (weapon != WeaponKind::ThrowingKnife) {
          take(input, WeaponKind::ThrowingKnife);
        } else {
          // Beside the desk, because his guns turn slowly.
          input.movement = toward({322, 204});
          // A knife that comes while he draws his guns or loses a hand does nothing.
          const bool open = state.pose != BossPose::Draw && state.pose != BossPose::Hit;
          input.attackPressed = open && glm::distance(player.position(), state.boss) < 130 && tick_ % 4 == 0;
        }
        break;
      case HallPhase::Ringing:
        input.movement = toward({244, 204});
        // The view rests near the middle of the hall, and the crosshair is under the mouse.
        input.look = glm::vec2(240, 180) - player.camera().center;
        input.attackPressed = tick_ % 20 == 0;
        break;
      case HallPhase::GunLeft:
        input.movement = toward(state.revolver->position);
        input.secondaryPressed = tick_ % 10 == 0;
        break;
      case HallPhase::Armed: input.movement = player.position().y > 92 ? toward({80, 88}) : glm::vec2(std::clamp(80 - player.position().x, -1.0F, 1.0F), -1); break;
      default: break;
    }
    return input;
  }

  WalkRun& run_;
  bool mortal_;
  i32 tick_ = 0;
};

}
