#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The morning of Assault. The player comes home from the hospital in a gown, and the police have sealed his flat.
namespace oh {

// objPoliceTape between the hall and the living room.
struct PoliceTape {
  SpriteDraw whole;
  SpriteDraw torn;
  // The player tears it. The tape is a part of these pictures.
  std::vector<SpriteDraw> tear;
  CollisionBox bounds{};
};

struct WardrobeArt final : SceneArt {
  std::vector<SpriteDraw> gown;
  std::vector<SpriteDraw> legs;
  // Only the flat has the rest.
  std::optional<PoliceTape> tape;
  CollisionBox basket{};
  SpriteDraw trousers;
  SpriteDraw jacket;
  CollisionBox jacketBounds{};
  SpriteDraw arrow;
  // In the hall, he comes in here from the street.
  std::optional<glm::vec2> entrance;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;

  bool hasClothes() const { return !jacket.texture.empty(); }
};

struct WardrobeState {
  // He walks into the house by himself. Empty before the first step.
  std::optional<bool> arrived;
  std::optional<f32> tearing;
  bool tapeTorn = false;
  // The clothes lie beside the basket.
  bool emptied = false;
  i32 wait = 10;
};

class WardrobeScene final : public Scene {
public:
  explicit WardrobeScene(std::shared_ptr<const WardrobeArt> pictures) : art_(std::move(pictures)) {}

  WardrobeState wardrobe;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void reshape(RoomShape& shape) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;

private:
  bool wearsGown(const Player& player) const;
  void comeHome(const SceneWorld& world);
  void tearTape(const SceneWorld& world);
  void dress(const SceneWorld& world);

  std::shared_ptr<const WardrobeArt> art_;
};

}
