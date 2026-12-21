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

// The dumpster that the player puts the briefcase into, and the man who guards it.
struct AlleyArt final : SceneArt {
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
  SpriteDraw arrow;
  std::vector<SpriteDraw> depositFrames;
  std::vector<SpriteDraw> vomitFrames;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

struct AlleyEncounter {
  i32 ticks = 0;
  // He was still busy at the dumpster when this step began, so the last step of the pose belongs to it.
  bool deposits = false;

  // The deposit pose starts at frame 1 and advances by 0.5; the lid advances by 0.2.
  bool depositing() const { return ticks < 10; }
  usize lidFrame() const { return static_cast<usize>(ticks / 5); }
};

class AlleyScene final : public Scene {
public:
  explicit AlleyScene(std::shared_ptr<const AlleyArt> pictures) : art_(std::move(pictures)) {}

  // Empty until the player gets rid of the briefcase.
  std::optional<AlleyEncounter> encounter;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const RoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;
  std::optional<Music> music(const RoomState& state) const override;

  const AlleyArt& art() const { return *art_; }

private:
  // He carries the briefcase and stands at the opening of the dumpster.
  bool reachesBin(const Player& player, const Room& room) const;
  bool deposit(const SceneWorld& world);
  // The player throws up after he has killed the man.
  void sicken(const SceneWorld& world) const;
  bool cleared(const RoomState& state) const;

  f32 arrowPhase_ = 0;

  std::shared_ptr<const AlleyArt> art_;
};

}
