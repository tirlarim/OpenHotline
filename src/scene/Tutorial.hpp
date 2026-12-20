#pragma once

#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

// A beggar explains the game to the player.
struct TutorialArt final : SceneArt {
  glm::vec2 position;
  std::vector<SpriteDraw> frames;
  // Points at whatever he talks about.
  SpriteDraw arrow;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

class TutorialScene final : public Scene {
public:
  explicit TutorialScene(std::shared_ptr<const TutorialArt> pictures) : art_(std::move(pictures)) {}

  i32 stage = 0;
  // Steps until the next words.
  i32 wait = 30;
  // He turns to the player.
  f32 angle = 270;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;

private:
  void explain(const SceneWorld& world);

  std::shared_ptr<const TutorialArt> art_;
};

}
