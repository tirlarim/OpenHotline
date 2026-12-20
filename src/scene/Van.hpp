#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The end of Deadline. A van breaks through the front door of the office. Its driver shoots and throws burning bottles
// while his men get out. When nobody is left, he gives up, and the player ends it.
namespace oh {

struct VanState;

struct VanArt final : SceneArt {
  CollisionBox body{};
  // The van comes to rest almost level. This is the obstacle that it makes then.
  CollisionBox parkedBounds(const VanState& van) const;
  // With whole and with broken lights.
  std::vector<SpriteDraw> drive;
  std::vector<SpriteDraw> open;
  // Without a roof over the doors, and then with the driver at his window.
  SpriteDraw top;
  std::vector<SpriteDraw> crew;
  SpriteDraw floor;
  SpriteDraw door;
  SpriteDraw head;

  std::vector<SpriteDraw> bottle;
  CollisionBox bottleMask{};
  std::vector<SpriteDraw> burst;
  std::vector<SpriteDraw> spray;
  std::vector<SpriteDraw> flames;
  // How far the fire reaches in each frame of the burst.
  std::vector<f32> reach;
  // Whoever touches the fire runs around and falls.
  std::vector<SpriteDraw> burningWalk;
  std::vector<SpriteDraw> burningLegs;
  std::vector<SpriteDraw> burnt;

  // What the van leaves of the doors and three pillars.
  std::vector<SpriteDraw> leaf;
  std::vector<CollisionBox> leafMasks;
  std::vector<SpriteDraw> pillars;

  // The driver on his feet, on his knees and below the fists of the player.
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> kneel;
  CollisionBox kneelMask{};
  std::vector<SpriteDraw> beating;
  std::vector<SpriteDraw> breaking;
  SpriteDraw corpse;
  std::vector<SpriteDraw> burning;
  SpriteDraw ash;
  // The player beside him.
  std::vector<SpriteDraw> lighter;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

enum class VanPhase : u8 { Drive, Open, FirstMen, OtherMen, Empty, Surrender, Kneel, Beating, Breaking, Lighter, Burning };

struct VanState {
  struct Bottle {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 angle;
    f32 speed = 8;
    // The source counts the first step before the bottle moves, so it bursts at the feet of the player and not behind him.
    f32 flown = 8;
    f32 limit = 0;
  };
  struct Fire {
    glm::vec2 position;
    f32 angle;
    // The fire burns on after the burst.
    f32 frame = 0;
  };
  struct BurningMan {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 turn = 0;
    i32 life = 200;
    f32 frame = 0;
  };
  struct Leaf {
    glm::vec2 position;
    glm::vec2 previous;
    f32 direction;
    f32 angle;
    f32 speed = 2;
    f32 frame = 0;
  };

  glm::vec2 position;
  glm::vec2 previous;
  f32 direction = 270;
  f32 angle = 270;
  f32 previousAngle = 270;
  f32 speed = 12;
  VanPhase phase = VanPhase::Drive;
  bool dented = false;
  bool braked = false;
  bool pastPillars = false;
  f32 frame = 0;
  f32 doorAngle = 0;
  f32 headAngle = 90;
  // Steps until the next bullet or the next man.
  i32 wait = 0;
  // The men in the van, and those who have left it.
  i32 crew = 5;
  usize landed = 0;
  bool manned = false;
  bool thrown = false;
  std::vector<Bottle> bottles;
  std::vector<Fire> fires;
  std::vector<BurningMan> burning;
  std::vector<Leaf> leaves;

  glm::vec2 driver{0, 0};
  glm::vec2 previousDriver{0, 0};
  i32 driverWait = 0;
  // The driver is dead, and the player may go to his car.
  bool over = false;

  bool parked() const { return phase > VanPhase::Drive; }
  bool fights() const { return phase < VanPhase::Surrender; }
  // The player has no weapon and only walks. At first he does not even walk.
  bool calm() const { return !fights() && !over; }
  bool hidesPlayer() const { return calm() && phase >= VanPhase::Beating; }
};

class VanScene final : public Scene {
public:
  explicit VanScene(std::shared_ptr<const VanArt> pictures) : art_(std::move(pictures)) {}

  // Empty until the player is on his way to the car and the van breaks in.
  std::optional<VanState> attack;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void reshape(RoomShape& shape) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;
  std::optional<Music> music(const WalkRoomState& state) const override;

  const VanArt& art() const { return *art_; }

private:
  void drive(const SceneWorld& world);
  // Nobody may stay in the corner of an obstacle that was not there a moment ago.
  void stepAside(const SceneWorld& world) const;
  void runOver(const SceneWorld& world) const;
  // The driver shoots and throws bottles while his men get out.
  void defend(const SceneWorld& world);
  void stepLeaves(const SceneWorld& world);
  void stepBottles(const SceneWorld& world);
  // The fires spread to whoever touches them.
  void stepFires(const SceneWorld& world);
  void stepBurningMen(const SceneWorld& world);
  void surrender(const SceneWorld& world);
  void finishDriver(const SceneWorld& world);
  void burnDriver(const SceneWorld& world);
  bool holdsPlayer(const Talk& talk) const;
  void drawFires(std::vector<SpriteDraw>& draws, i32 ticks) const;
  // The driver when he has given up, and the player beside him.
  void drawDriver(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const;

  std::shared_ptr<const VanArt> art_;
};

}
