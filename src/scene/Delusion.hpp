#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

// The third visit to the store. A man with a destroyed face lies in front of the counter, and the clerk says that he is
// not there. Then he is gone, and somebody else stands in the toilet.
struct DelusionArt final : SceneArt {
  std::vector<SpriteDraw> corpse;
  std::vector<SpriteDraw> stranger;
  CollisionBox strangerBounds{};
  // Where the player stands to talk to the clerk.
  CollisionBox counter{};

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

struct DelusionState {
  // What the player has heard so far.
  enum class Phase : u8 { Silence, Warning, Gurgle, Denial, Vanished, Farewell };
  Phase phase = Phase::Silence;
  // The frame of the dying man.
  f32 frame = 0;

  bool vanished() const { return phase >= Phase::Vanished; }
};

class DelusionScene final : public Scene {
public:
  explicit DelusionScene(std::shared_ptr<const DelusionArt> pictures) : art_(std::move(pictures)) {}

  DelusionState delusion;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void reshape(RoomShape& shape) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;

private:
  void listen(const SceneWorld& world);

  std::shared_ptr<const DelusionArt> art_;
};

}
