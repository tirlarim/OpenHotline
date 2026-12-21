#pragma once
#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The hospital of Trauma. The player has no weapon there and must not be seen.
namespace oh {

// A doctor who walks along the walls, or a policeman who reads a newspaper.
struct StaffPost {
  glm::vec2 position;
  f32 direction;
  bool police;
};

struct Keycard {
  SpriteDraw card;
  CollisionBox bounds;
};

// The player climbs out of this window, goes down the wall and comes back in at the lower one.
struct WardWindow {
  CollisionBox touch;
  SpriteDraw window;
  SpriteDraw sill;
  std::vector<SpriteDraw> casement;
  SpriteDraw arrow;
  glm::vec2 start;
  std::vector<SpriteDraw> climbOut;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> climbIn;
};

// Two leaves that slide apart for the player.
struct SlidingDoors {
  std::vector<SpriteDraw> frames;
  // The closed doors.
  CollisionBox bounds;

  // Where the leaves are in this frame.
  std::array<CollisionBox, 2> leaves(usize frame) const;
};

// The doctor and the policeman beside the bed.
struct BedsideTalk {
  std::vector<SpriteDraw> doctor;
  std::vector<SpriteDraw> police;
};

struct HospitalArt final : SceneArt {
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> headache;
  std::vector<SpriteDraw> unlock;

  CollisionBox staffMask;
  std::vector<SpriteDraw> doctorWalk;
  std::vector<SpriteDraw> doctorLegs;
  std::vector<SpriteDraw> doctorPoint;
  std::vector<SpriteDraw> policeRead;
  std::vector<SpriteDraw> policePoint;
  std::vector<StaffPost> staff;

  std::vector<SpriteDraw> noise;
  SpriteDraw arrow;
  std::optional<Keycard> keycard;
  std::optional<usize> lockedDoor;
  std::optional<WardWindow> window;
  std::optional<SlidingDoors> exit;
  std::optional<BedsideTalk> talk;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

struct StaffState {
  glm::vec2 position;
  f32 direction;
  f32 frame = 0;
  bool police = false;
  // He has seen the player and points at him.
  bool alarmed = false;
  // A policeman looks over his newspaper now and then. Steps until he changes his mind.
  bool looksUp = false;
  i32 wait = 100;
};

// What the player sees twice: two copies of the picture in their own colors, which float around.
struct DoubleVision {
  struct Ghost {
    glm::vec2 offset{0, 0};
    // A hue of GameMaker, from 0 to 255.
    f32 hue = 0;
  };
  std::array<Ghost, 2> ghosts{Ghost{.hue = 0}, Ghost{.hue = 155}};
  // From 0.1 for somebody who rests to 1.25, where the headache begins.
  f32 dizziness = 0.1F;
};

struct HospitalState {
  DoubleVision vision;
  std::vector<StaffState> staff;
  f32 walkFrame = 0;
  // The frame of the headache and of opening the door with the card.
  std::optional<f32> headache;
  std::optional<f32> unlocking;
  f32 shake = 0;
  bool hasCard = false;
  // The player climbs, goes along the wall and climbs back.
  enum class WindowPhase : u8 { Closed, Out, Along, In, Open };
  WindowPhase window = WindowPhase::Closed;
  f32 windowFrame = 0;
  i32 windowSteps = 0;
  f32 exitFrame = 0;
  // Steps until the elevator goes down with the player.
  i32 boardingWait = 15;
  // Who has found the player outside of his room.
  std::optional<usize> witness;
  // Steps until the game remembers this moment.
  i32 checkpointWait = 2;
  // The words that the doctor and the policeman have said, and the steps until the next ones.
  usize words = 0;
  i32 wordWait = 40;
  std::array<f32, 2> speakerFrames{};

  bool outside() const { return window == WindowPhase::Out || window == WindowPhase::Along || window == WindowPhase::In; }
};

// The patient walks, turns and sees in his own way, so this scene takes the whole step of the player.
class HospitalScene final : public Scene {
public:
  explicit HospitalScene(std::shared_ptr<const HospitalArt> pictures) : art_(std::move(pictures)) {}

  HospitalState ward;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const RoomState& state) const override;
  void reshape(RoomShape& shape) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  // The noise and the black bars of objDizzy lie over the room, below the words.
  void drawOver(std::vector<SpriteDraw>& draws, const SceneFacts& facts, glm::vec2 viewSize) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;

  const HospitalArt& art() const { return *art_; }

private:
  void stepPlay(const SceneWorld& world);
  void stepVision(const SceneWorld& world);
  void stepStaff(const SceneWorld& world);
  void walkDizzily(const SceneWorld& world, glm::vec2 direction);
  // What a reach of the hand would do here.
  std::optional<UseAction> reachable(const SceneFacts& facts) const;
  void reachOut(const SceneWorld& world);
  void stepUnlocking(const SceneWorld& world);
  void stepOutside(const SceneWorld& world, const PlayerInput& input);
  void stepElevators(const SceneWorld& world);
  void stepExit(const SceneWorld& world);
  void stepBedsideTalk(const SceneWorld& world);
  void stepCamera(const SceneWorld& world) const;
  bool patientTurns() const { return !art_->talk && !ward.headache && !ward.unlocking && !ward.outside(); }

  std::shared_ptr<const HospitalArt> art_;
};

}
