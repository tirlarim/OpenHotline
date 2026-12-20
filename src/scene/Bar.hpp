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

// The bar where his story begins. He shakes the man who brought him into it.
struct BarArt final : SceneArt {
  glm::vec2 position;
  std::vector<SpriteDraw> shake;
  std::vector<SpriteDraw> push;
  std::vector<SpriteDraw> keeper;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

struct BarState {
  enum class Phase : u8 { Silence, Threat, Push, Answer, Over };
  Phase phase = Phase::Silence;
  i32 wait = 60;
  f32 frame = 0;
  // The man slides over the floor and loses his mask.
  struct Keeper {
    glm::vec2 position;
    f32 speed = 3;
    f32 frame = 0;
    bool spoke = false;
  };
  std::optional<Keeper> keeper;
};

class BarScene final : public Scene {
public:
  explicit BarScene(std::shared_ptr<const BarArt> pictures) : art_(std::move(pictures)) {}

  BarState bar;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;

private:
  void act(const SceneWorld& world);
  void slideKeeper(const SceneWorld& world);

  std::shared_ptr<const BarArt> art_;
};

}
