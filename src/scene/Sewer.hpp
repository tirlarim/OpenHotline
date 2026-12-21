#pragma once
#include "GmxScene.hpp"
#include "Scene.hpp"
#include <types/types.h>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

// The man in the secret sewer of Full House. He speaks to the player and dies.
struct SewerArt final : SceneArt {
  std::vector<SpriteDraw> talk;
  std::vector<SpriteDraw> die;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

enum class CrocodilePhase : u8 { Waits, Talks, Dies };

class SewerScene final : public Scene {
public:
  explicit SewerScene(std::shared_ptr<const SewerArt> pictures) : art_(std::move(pictures)) {}

  CrocodilePhase phase = CrocodilePhase::Waits;
  f32 frame = 0;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const RoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;

private:
  std::shared_ptr<const SewerArt> art_;
};

}
