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

// The telephone on the last floor of Neighbors. It rings when everybody is dead.
struct TelephoneArt final : SceneArt {
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
  SpriteDraw arrow;
  // The player holds the receiver.
  std::vector<SpriteDraw> call;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

struct TelephoneState {
  i32 wait = 160;
  i32 ringSteps = 0;
  bool answered = false;
  // Steps since the player has taken the receiver. Empty when he does not hold it.
  std::optional<i32> call;

  bool rings() const { return wait == 0 && !answered; }
};

class TelephoneScene final : public Scene {
public:
  explicit TelephoneScene(std::shared_ptr<const TelephoneArt> pictures) : art_(std::move(pictures)) {}

  TelephoneState phone;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;

private:
  void ring(const SceneWorld& world);
  bool reachesPhone(const Player& player, const Room& room) const;
  bool answer(const SceneWorld& world);

  std::shared_ptr<const TelephoneArt> art_;
};

}
