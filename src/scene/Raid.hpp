#pragma once

#include "Collision.hpp"
#include "Enemy.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace oh {

// The police storm the den of Crackdown when the player has almost cleared its upper floor. Nothing kills them.
struct RaidArt final : SceneArt {
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> stumble;
  // The first officer gives a sign and kicks the door in.
  std::vector<SpriteDraw> sign;
  std::vector<SpriteDraw> kick;
  glm::vec2 leader{0, 0};
  // The others come from here in pairs.
  glm::vec2 crew{0, 0};
  // The foot of the red beam of a sniper, who aims through the windows.
  glm::vec2 sniper{0, 0};
  struct Window {
    SpriteDraw whole;
    SpriteDraw broken;
    CollisionBox bounds;
  };
  std::vector<Window> windows;
  // The van and the cars that stand in front of the house afterwards.
  struct Vehicle {
    SpriteDraw draw;
    CollisionBox bounds;
    bool shadow;
  };
  std::vector<Vehicle> vehicles;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

struct Officer {
  EnemyState body;
  // The wall that he follows is on his right for 1 and on his left for -1.
  f32 side = 1;
  // The degrees that he has gone around a table or a pillar.
  i32 circled = 0;
  // The frame of his stumble after a shot or a slammed door, and the way that it pushes him.
  std::optional<f32> stumble;
  glm::vec2 push{0, 0};
};

enum class RaidPhase : u8 { Waiting, Approach, Sign, Kick, Entry, Inside };

struct RaidState {
  RaidPhase phase = RaidPhase::Waiting;
  // The police car is heard before anybody comes.
  bool siren = false;
  glm::vec2 leader{0, 0};
  f32 frame = 0;
  // The pairs that are still outside, and the steps until the next one.
  i32 pairs = 4;
  i32 pairDelay = 1;
  std::vector<Officer> officers;
  // The upper end of the beam.
  glm::vec2 beam{0, 0};
  f32 beamSway = 0;
  i32 beamSteps = 0;
  // The sniper stops his beam where he has fired.
  bool fired = false;
  std::vector<bool> brokenWindows;

  // He searches as long as the police are in the house.
  bool sniperAims() const { return phase != RaidPhase::Waiting; }
};

// Everybody but the dogs drops his weapon and raises his hands.
void surrenderOutlaws(WalkRoomState& state);

class RaidScene final : public Scene {
public:
  explicit RaidScene(std::shared_ptr<const RaidArt> pictures) : art_(std::move(pictures)) {}

  RaidState raid;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void reshape(RoomShape& shape) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;
  std::optional<Music> music(const WalkRoomState& state) const override;
  // A bullet of the player stops at the armor of an officer and makes him stumble. So does one that another officer has
  // fired at an outlaw.
  bool stopBullet(const Bullet& bullet, const CollisionShape& shape, const WalkRoom& room, WalkRoomState& state) override;

  const RaidArt& art() const { return *art_; }

private:
  // The police are in the entrance when the player comes back from its upper floor.
  void surround(const SceneWorld& world);
  void assault(const SceneWorld& world);
  void kickDoorIn(const SceneWorld& world) const;
  void aimSniper(const SceneWorld& world);
  // Nobody can kill the police, but a blow sends an officer to the floor for a while.
  void takeStrikes(const SceneWorld& world);
  void drawBeam(std::vector<SpriteDraw>& draws, i32 ticks) const;

  std::shared_ptr<const RaidArt> art_;
};

}
