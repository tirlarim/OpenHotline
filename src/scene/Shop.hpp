#pragma once

#include "Collision.hpp"
#include "Decoration.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

// The man behind the counter and what he gives away.
struct ShopArt final : SceneArt {
  std::vector<SpriteDraw> clerk;
  // The barkeeper mixes the gift only after the talk.
  std::vector<SpriteDraw> serve;
  f32 clerkSpeed = 0;
  // The direction from him to his customers.
  glm::vec2 front{0, 0};
  // Where the player stands to talk to him.
  CollisionBox counter;
  // A dead man in front of the shop who speaks to everybody that comes near.
  std::optional<glm::vec2> deadMan;
  // objDeadTable: two dead men at a table of the bar. They look up while one of them speaks.
  std::vector<SpriteDraw> deadTable;
  // The men in front of the second store and their victim, who stays there.
  std::vector<CollisionBox> gang;
  CollisionBox victim{};
  // What can be seen as long as they threaten him, when he is dead, and in both cases.
  std::vector<Decoration> threat;
  std::vector<Decoration> murder;
  std::vector<Decoration> floor;
  // Empty if he gives nothing away.
  SpriteDraw gift;
  bool givesAway() const { return !gift.texture.empty(); }
  CollisionBox giftBounds;
  // The side of the gift with its arrow.
  glm::vec2 giftSide{0, 0};
  SpriteDraw arrow;
  // On the third visit to the store, the clerk has something else in mind.
  bool talks = true;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

struct ShopState {
  // The clerk has spoken, and his gift is gone.
  bool greeted = false;
  bool giftTaken = false;
  // Now and then three men threaten a fourth one in front of the second store. He is dead when the player comes out.
  enum class Threat : u8 { None, Present, Over };
  Threat threat = Threat::None;
  // Steps since the barkeeper began to mix the drink.
  i32 serveSteps = 0;
  // First the dead man speaks, and after a short silence his dog.
  enum class DeadMan : u8 { Silent, Spoke, Over };
  DeadMan deadMan = DeadMan::Silent;
  i32 dogWait = 20;
  // The men at the table have said what they think of the player. The frame of the two.
  bool tableMet = false;
  f32 tablePose = 0;
};

class ShopScene final : public Scene {
public:
  explicit ShopScene(std::shared_ptr<const ShopArt> pictures) : art_(std::move(pictures)) {}

  ShopState shop;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void reshape(RoomShape& shape) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;

private:
  void serve(const SceneWorld& world);
  void stepThreat(const SceneWorld& world);
  void meetDogOwner(const SceneWorld& world);
  void passDeadTable(const SceneWorld& world);
  bool giftReady() const;
  void drawGift(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const;

  std::shared_ptr<const ShopArt> art_;
};

}
