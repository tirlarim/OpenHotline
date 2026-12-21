#pragma once
#include "Collision.hpp"
#include "Conversation.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"
#include <types/types.h>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

// A window of the hotel suite. The player climbs out, walks along the wall and steps onto the balcony.
struct Ledge {
  // The player opens the window when he touches this.
  CollisionBox touch;
  SpriteDraw window;
  std::optional<glm::vec2> shadow;
  SpriteDraw sill;
  // The open casement.
  std::vector<SpriteDraw> casement;
  SpriteDraw arrow;
  // Where he stands outside.
  glm::vec2 start;
  std::vector<SpriteDraw> climbOut;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> climbOver;
};

// The janitors look at the player and say nothing.
struct Janitor {
  glm::vec2 position;
  Face face;
};

// The case with the fire axe opens at a touch.
struct AxeCase {
  std::vector<SpriteDraw> frames;
  CollisionBox touch;
  glm::vec2 drop;
};

struct HotelState {
  // Steps since the player has opened the window. He can do it once.
  std::optional<i32> windowSteps;
  bool axeTaken = false;
  bool janitorMet = false;
};

// What the hotel hides. A janitor can be in another house too.
struct HotelArt final : SceneArt {
  std::optional<Ledge> ledge;
  std::optional<Janitor> janitor;
  std::optional<AxeCase> axeCase;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

// The way of the player outside of the window.
struct LedgeWalk {
  enum class Phase : u8 { Out, Along, Over };
  Phase phase = Phase::Out;
  f32 frame = 0;
};

class HotelScene final : public Scene {
public:
  explicit HotelScene(std::shared_ptr<const HotelArt> pictures) : art_(std::move(pictures)) {}

  HotelState hotel;
  std::optional<LedgeWalk> walk;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  f32 musicVolume() const override { return volume_; }

private:
  // He stands at the window that leads out to the ledge.
  bool reachesWindow(const Player& player, const Room& room) const;
  bool openWindow(const SceneWorld& world);
  void walkOutside(const SceneWorld& world);
  void meetJanitor(const SceneWorld& world);
  void openAxeCase(const SceneWorld& world);
  // The frames of the phase of the walk.
  const std::vector<SpriteDraw>& frames() const;

  // The janitor makes it quiet while he looks at the player.
  f32 volume_ = 1;

  std::shared_ptr<const HotelArt> art_;
};

}
