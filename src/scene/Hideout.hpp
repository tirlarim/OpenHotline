#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

// The man who hides in the last room of the restaurant.
struct HideoutArt final : SceneArt {
  glm::vec2 position;
  CollisionBox mask;
  std::vector<SpriteDraw> shake;
  std::vector<SpriteDraw> calm;
  std::vector<SpriteDraw> held;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

struct HideoutState {
  enum class Phase : u8 { Hidden, Noticed, Silence, Question, Pause, Answer, Over };
  Phase phase = Phase::Hidden;
  glm::vec2 position{0, 0};
  f32 direction = 0;
  f32 frame = 0;
  i32 wait = 0;

  // The biker holds him by the collar.
  bool held() const { return phase >= Phase::Silence && phase <= Phase::Answer; }
};

class HideoutScene final : public Scene {
public:
  explicit HideoutScene(std::shared_ptr<const HideoutArt> pictures) : art_(std::move(pictures)) {}

  HideoutState man;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;

private:
  void act(const SceneWorld& world);
  void speak(const SceneWorld& world);

  std::shared_ptr<const HideoutArt> art_;
};

}
