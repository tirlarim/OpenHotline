#pragma once
#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"
#include <types/types.h>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The last chapter of the biker: the house of the two janitors, their computer, and the sewer below it.
namespace oh {

// objJanitorComputer
struct TerminalArt {
  // The middle of the desk, and the place of the biker in front of it.
  glm::vec2 position;
  glm::vec2 seat;
  CollisionBox touch;
  std::vector<SpriteDraw> typing;
  SpriteDraw arrow;
};

struct TerminalState {
  // Steps since he began to type. Empty while he does something else.
  std::optional<i32> steps;
  bool spoke = false;
  // He has tried it once.
  bool used = false;
};

// objJanitorNotice and objJanitorFlee: he cleans the hall, sees the biker and runs away.
struct CleanerArt final : SceneArt {
  glm::vec2 position;
  std::vector<SpriteDraw> clean;
  // It stays there, and nobody walks through it.
  SpriteDraw mop;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  CollisionBox mask;
  TerminalArt terminal;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

struct CleanerState {
  enum class Phase : u8 { Cleans, Smirks, Flees, Gone };
  Phase phase = Phase::Cleans;
  glm::vec2 position{0, 0};
  glm::vec2 previous{0, 0};
  f32 speed = 0.5F;
  f32 frame = 0;
  // Steps until the view goes back to the biker, and then until he can move again.
  i32 wait = 60;

  bool holdsPlayer() const { return phase == Phase::Smirks || phase == Phase::Flees; }
};

// objJanitor, objJanitorDennisDie and objBikerKillJonatan
struct JanitorsArt final : SceneArt {
  struct Place {
    glm::vec2 position;
    // This one begins to talk. Both of them answer.
    bool speaks;
  };
  std::vector<Place> places;
  std::vector<SpriteDraw> walk;
  // The second one shows what he thinks of the biker.
  std::vector<SpriteDraw> finger;
  std::vector<SpriteDraw> fall;
  std::vector<SpriteDraw> finish;
  CollisionBox mask;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

struct JanitorsState {
  enum class Phase : u8 { Waiting, Talking, Over };
  Phase phase = Phase::Waiting;
  struct Man {
    glm::vec2 position;
    bool speaks;
    f32 direction = 90;
    bool gone = false;
  };
  std::vector<Man> men;
  f32 fingerFrame = 0;
  // The first one slides over the floor and bleeds when he lies still.
  struct Body {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 speed = 2;
    f32 frame = 0;
    bool bled = false;
  };
  std::optional<Body> body;
  // The biker himself is in these pictures until the second one lies on the floor.
  struct Finish {
    glm::vec2 position;
    f32 direction;
    f32 frame = 0;
    bool bled = false;
    bool over = false;
  };
  std::optional<Finish> finish;

  bool holdsPlayer() const { return phase == Phase::Talking || (finish && !finish->over); }
};

class CleanerScene final : public Scene {
public:
  explicit CleanerScene(std::shared_ptr<const CleanerArt> pictures) : art_(std::move(pictures)) {}

  CleanerState man;
  TerminalState terminal;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const RoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;
  f32 musicVolume() const override { return volume_; }

private:
  bool holdsPlayer() const { return man.holdsPlayer() || terminal.steps; }
  void clean(const SceneWorld& world);
  void type(const SceneWorld& world);
  // In the source the biker gets only one try. Whoever solves the puzzle of the letters after that had to start the chapter again.
  bool offersTerminal(const Player& player, const RoomState& state) const;
  // He stands at the desk and may sit down to type.
  bool reachesTerminal(const Player& player, const Room& room, const RoomState& state) const;
  // The view goes to the janitor and comes back to the biker.
  void moveView(const SceneWorld& world) const;

  f32 volume_ = 1;

  std::shared_ptr<const CleanerArt> art_;
};

class JanitorsScene final : public Scene {
public:
  explicit JanitorsScene(std::shared_ptr<const JanitorsArt> pictures) : art_(std::move(pictures)) {}

  JanitorsState talk;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const RoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;
  f32 musicVolume() const override { return volume_; }

private:
  // After the talk he takes out his cleaver again, until both of them are dead.
  bool armed() const { return talk.phase == JanitorsState::Phase::Over && !talk.finish; }
  void speak(const SceneWorld& world);
  void fight(const SceneWorld& world);

  f32 volume_ = 1;

  std::shared_ptr<const JanitorsArt> art_;
};

}
