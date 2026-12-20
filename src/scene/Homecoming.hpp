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

// The story between Deadline and the hospital: the murderer in the apartment, and the dream of the player in his coma.
namespace oh {

// The murderer of the girl sits on the couch and waits for the player.
struct MurderArt final : SceneArt {
  glm::vec2 position;
  // He looks for the player with this.
  CollisionBox mask;
  SpriteDraw sitting;
  SpriteDraw legs;
  SpriteDraw aiming;
  SpriteDraw head;
  // The girl in the bathroom.
  glm::vec2 girl{0, 0};

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
};

struct MurderState {
  enum class Phase : u8 { Waiting, Talking, Shooting };
  Phase phase = Phase::Waiting;
  f32 angle = 270;
  // Steps until the next shot. He takes aim before the first one.
  i32 wait = 40;
  bool girlMet = false;
  // The player lies on the floor as he does in his dream.
  bool over = false;
};

// The apartment as the player dreams it, with his hospital bed behind a door.
struct ComaArt final : SceneArt {
  // The man who talks for the last time.
  std::vector<SpriteDraw> speaker;
  CollisionBox mask;
  std::vector<SpriteDraw> legs;
  // On the way to his bed the player turns into the patient. Then his head bursts.
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> burst;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
};

struct ComaState {
  enum class Phase : u8 { Arrival, Talking, Awake, Patient, Bursting, Dead };
  Phase phase = Phase::Arrival;
  f32 frame = 0;
  i32 wait = 0;

  bool patient() const { return phase >= Phase::Patient; }
  // Nobody controls the player any more.
  bool ends() const { return phase >= Phase::Bursting; }
};

class MurderScene final : public Scene {
public:
  explicit MurderScene(std::shared_ptr<const MurderArt> pictures) : art_(std::move(pictures)) {}

  MurderState murder;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;

private:
  void act(const SceneWorld& world);

  std::shared_ptr<const MurderArt> art_;
};

class ComaScene final : public Scene {
public:
  explicit ComaScene(std::shared_ptr<const ComaArt> pictures) : art_(std::move(pictures)) {}

  ComaState coma;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;

private:
  void dream(const SceneWorld& world);

  std::shared_ptr<const ComaArt> art_;
};

}
