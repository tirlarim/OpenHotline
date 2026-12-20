#pragma once

#include "Scene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The end of Highball. Two men chant at a pentagram in the middle of the bowling alley, behind a door that never opens.
// When everybody else is dead, one of them has heard something.
namespace oh {

struct RitualArt final : SceneArt {
  // The view goes there while they speak.
  glm::vec2 victim;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& /*depths*/) const override {}
};

enum class RitualPhase : u8 { Waiting, Chant, Question, Scolding, Over };

struct RitualState {
  RitualPhase phase = RitualPhase::Waiting;
  // Steps until the next of them speaks.
  i32 wait = 0;

  // The player can only look around while they speak.
  bool holdsPlayer() const { return phase != RitualPhase::Waiting && !over(); }
  bool over() const { return phase == RitualPhase::Over; }
};

class RitualScene final : public Scene {
public:
  explicit RitualScene(std::shared_ptr<const RitualArt> pictures) : art_(std::move(pictures)) {}

  RitualState ritual;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;

private:
  void speak(const SceneWorld& world);

  std::shared_ptr<const RitualArt> art_;
};

}
