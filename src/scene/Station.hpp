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

// The police station of Assault: the gates that find metal, the chief, and the man in the cell.
namespace oh {

// objMetalDetector. It rings for a while after somebody has carried metal through it.
struct MetalDetector {
  SpriteDraw gate;
  std::vector<SpriteDraw> alarm;
  CollisionBox bounds;
};

// The third floor. The murderer of the girl sits behind a door that needs a key.
struct Prison {
  SpriteDraw keys;
  CollisionBox keysBounds{};
  SpriteDraw files;
  CollisionBox filesBounds{};
  // The place of the cell door in the list of doors.
  usize door = 0;
  std::vector<SpriteDraw> unlock;
  // The place to the right of this corner and above it.
  glm::vec2 cell{0, 0};
  glm::vec2 prisoner{0, 0};
  CollisionBox prisonerMask{};
  std::vector<SpriteDraw> walk;
  // He lies on the floor after a blow or after a shot, and then the player kills him.
  SpriteDraw beaten;
  SpriteDraw shot;
  std::vector<SpriteDraw> strangle;
  std::vector<SpriteDraw> dead;
  SpriteDraw arrow;
};

enum class PrisonerPhase : u8 { Pacing, Excuses, Standing, Falling, Confession, Lying, Strangled, Dead };

struct PrisonState {
  // The chief speaks to his men while the player waits in the elevator.
  enum class Chief : u8 { Arrival, Speech, Over };
  Chief chief = Chief::Arrival;
  // Steps until the next thing happens.
  i32 wait = 40;
  bool keysTaken = false;
  bool filesTaken = false;
  // The frame of the player who unlocks the cell.
  std::optional<f32> unlocking;
  PrisonerPhase phase = PrisonerPhase::Pacing;
  glm::vec2 prisoner{0, 0};
  f32 direction = 180;
  f32 speed = 0.5F;
  // He goes to the left, or turns to that side.
  bool leftward = true;
  f32 frame = 0;
  bool wasShot = false;
  // The bullets that hit him in the last step, and their direction.
  i32 bullets = 0;
  f32 push = 0;

  // He has told the player about the files.
  bool filesKnown() const { return phase >= PrisonerPhase::Confession; }
};

struct StationArt final : SceneArt {
  std::vector<MetalDetector> detectors;
  std::optional<Prison> prison;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

class StationScene final : public Scene {
public:
  explicit StationScene(std::shared_ptr<const StationArt> pictures) : art_(std::move(pictures)) {}

  // The steps that each metal detector still rings.
  std::vector<i32> alarms;
  // Only on the third floor.
  std::optional<PrisonState> prison;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const RoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  // The prisoner stops a bullet of the player, but only after he has made his excuses.
  bool stopBullet(const Bullet& bullet, const CollisionShape& shape, const Room& room, RoomState& state) override;

  const StationArt& art() const { return *art_; }

private:
  bool ringing() const;
  void stepDetectors(const SceneWorld& world);
  void stepSpeech(const SceneWorld& world);
  void stepPrisoner(const SceneWorld& world);
  bool blocked(const SceneWorld& world, glm::vec2 shift) const;
  void pace(const SceneWorld& world);
  void takeBlow(const SceneWorld& world);
  // Takes the keys or the files.
  // The keys or the files are in reach, or the door of the cell that the keys open.
  bool reachesThings(const Player& player, const Room& room) const;
  bool reachesLock(const Player& player, const Room& room, const RoomState& state) const;
  bool takeThings(const SceneWorld& world);
  // Returns true when the player begins to open the cell.
  bool unlockCell(const SceneWorld& world);

  std::shared_ptr<const StationArt> art_;
};

}
