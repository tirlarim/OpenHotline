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

// A room with a bomb behind two doors. Whoever moves one of them sets it off.
struct BombArt final : SceneArt {
  // objExplosion: the flames fill the room and come out of its doorways, and the smoke stays for a while.
  glm::vec2 position{0, 0};
  std::vector<SpriteDraw> flames;
  std::vector<SpriteDraw> smoke;
  // The man with the bomb, and what is left of him.
  std::vector<SpriteDraw> carrier;
  std::vector<SpriteDraw> remains;
  SpriteDraw crater;
  // The man who works on the bomb and the one who looks on. The blast throws their bodies around.
  std::vector<SpriteDraw> tinker;
  SpriteDraw tinkerBody;
  CollisionBox tinkerMask{};
  SpriteDraw guard;
  SpriteDraw guardBody;
  CollisionBox guardMask{};
  SpriteDraw cables;
  std::vector<SpriteDraw> brokenCables;
  SpriteDraw window;
  std::vector<SpriteDraw> brokenWindow;
  std::vector<SpriteDraw> leaf;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

struct BombState {
  struct Body {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 speed;
  };
  // A door that flies out of its frame and breaks.
  struct Leaf {
    Body body;
    f32 frame = 0;
    bool broken = false;
  };

  // Since the explosion.
  i32 steps = 0;
  Body tinker;
  Body guard;
  std::vector<Leaf> leaves;

  // The music is quiet for four seconds and comes back slowly.
  f32 musicVolume() const;
};

class BombScene final : public Scene {
public:
  explicit BombScene(std::shared_ptr<const BombArt> pictures) : art_(std::move(pictures)) {}

  // Empty until the bomb goes off.
  std::optional<BombState> blast;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;

private:
  void explode(const SceneWorld& world);
  void killPlayer(const SceneWorld& world) const;

  std::shared_ptr<const BombArt> art_;
};

}
