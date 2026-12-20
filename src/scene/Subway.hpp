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

struct SubwayDoor {
  glm::vec2 position;
  bool opens;
};

// The train that comes when the player brings the briefcase back to the platform.
struct SubwayArt final : SceneArt {
  SpriteDraw draw;
  CollisionBox bounds;
  std::vector<SubwayDoor> doors;
  std::vector<SpriteDraw> frames;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

struct SubwayTrainState {
  i32 ticks = 0;
  bool solid = true;
  bool cleared = false;

  bool controlsLocked() const;
  bool enemiesSpawned() const;
  bool doorsClosing() const;
  usize doorFrame() const;
};

class SubwayScene final : public Scene {
public:
  explicit SubwayScene(std::shared_ptr<const SubwayArt> pictures) : art_(std::move(pictures)) {}

  // Empty until the train comes.
  std::optional<SubwayTrainState> train;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void reshape(RoomShape& shape) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;

private:
  void ride(const SceneWorld& world);
  // The men leave the train, and it waits until the last one is out.
  void unload(const SceneWorld& world);

  std::shared_ptr<const SubwayArt> art_;
};

}
