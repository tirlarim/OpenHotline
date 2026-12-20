#pragma once

#include "GmxScene.hpp"

#include "Scene.hpp"

#include <types/types.h>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The end of Vengeance. The man who runs the club waits behind the last door, and it opens only for a player who has left nobody alive.
namespace oh {

struct ClubOwnerArt final : SceneArt {
  // His place, and the direction that he looks in.
  glm::vec2 position;
  f32 direction;
  std::vector<SpriteDraw> talk;
  // He steps back, falls down and begs.
  std::vector<SpriteDraw> fall;
  // The player beats him to death.
  std::vector<SpriteDraw> finish;
  SpriteDraw corpse;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

enum class ClubOwnerPhase : u8 { Waiting, Notice, Talk, Fall, Plea, Begging, Finish, Dead };

struct ClubOwnerState {
  glm::vec2 position;
  glm::vec2 previous;
  // His feet point this way when he lies on the floor.
  f32 direction;
  ClubOwnerPhase phase = ClubOwnerPhase::Waiting;
  f32 frame = 0;
  // Steps until he speaks.
  i32 wait = 20;

  // The player can only look around while the man speaks and falls.
  bool holdsPlayer() const { return phase >= ClubOwnerPhase::Notice && phase <= ClubOwnerPhase::Plea; }
};

class ClubOwnerScene final : public Scene {
public:
  explicit ClubOwnerScene(std::shared_ptr<const ClubOwnerArt> pictures) : art_(std::move(pictures)) {}

  ClubOwnerState owner;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;

private:
  void act(const SceneWorld& world);
  // The source opens these doors without a sign, and also destroys the banner for the clear stage.
  void openOffice(const SceneWorld& world) const;
  void die(const SceneWorld& world);

  std::shared_ptr<const ClubOwnerArt> art_;
};

}
