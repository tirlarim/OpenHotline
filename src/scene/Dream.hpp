#pragma once

#include "Scene.hpp"

#include <types/types.h>

#include <memory>
#include <utility>
#include <vector>

namespace oh {

// Three people with masks speak to the player, each of them in a light of his own.
struct DreamArt final : SceneArt {
  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& /*depths*/) const override {}
};

class DreamScene final : public Scene {
public:
  explicit DreamScene(std::shared_ptr<const DreamArt> pictures) : art_(std::move(pictures)) {}

  i32 stage = 0;
  // Steps until the next words.
  i32 wait = 0;
  // Steps with the skip button down.
  i32 skip = 0;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;

private:
  void listen(const SceneWorld& world);

  std::shared_ptr<const DreamArt> art_;
};

}
