#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

// A way between two rooms that the player climbs: the manhole in the toilet of Full House, and the ladder below it.
// The janitors have the same two.
struct HatchArt final : SceneArt {
  // The manhole leads down, and the ladder leads up.
  bool down = false;
  glm::vec2 position{0, 0};
  // The player climbs when he touches this.
  CollisionBox touch{};
  std::filesystem::path destination;
  std::vector<SpriteDraw> climb;
  // A grate covers the manhole. The player opens it with a crowbar. The manhole of the janitors has none.
  SpriteDraw grate;
  std::vector<SpriteDraw> open;
  SpriteDraw arrow;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;

  bool covered() const { return !grate.texture.empty(); }
};

// The way of the player through it.
struct Climb {
  // He turns to the ladder, waits for a moment and climbs.
  f32 angle;
  i32 wait = 5;
  f32 frame = 0;

  // The next room appears while he does that.
  bool leaves() const { return angle == 0 && wait <= 0; }
};

struct HatchState {
  // The frame of the player who works on the grate.
  std::optional<f32> opening;
  bool open = false;
  // The player climbs down only once.
  bool used = false;
  // The grate slides away over the floor.
  glm::vec2 grateShift{0, 0};
  f32 grateSpeed = 0;
  f32 grateAngle = 0;
  f32 grateSpin = 0;
};

class HatchScene final : public Scene {
public:
  explicit HatchScene(std::shared_ptr<const HatchArt> pictures) : art_(std::move(pictures)) {}

  HatchState hatch;
  std::optional<Climb> climb;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;

private:
  bool ready(const SceneFacts& facts) const;
  // Returns true while the player opens the manhole or climbs.
  bool act(const SceneWorld& world);
  void stepClimb(const SceneWorld& world);
  void stepOpening(const SceneWorld& world);
  void startClimb(const SceneWorld& world);

  std::shared_ptr<const HatchArt> art_;
};

}
