#pragma once
#include "Collision.hpp"
#include "Effects.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"
#include <types/types.h>
#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The biker comes to the telephone company. Its people only run away from him, and then the first player comes for him.
namespace oh {

enum class OfficeRole : u8 { Employee, Worker, Executive };
inline constexpr usize officeRoles = 3;

struct OfficeLook {
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> dead;
};

struct PhoneRaidArt final : SceneArt {
  struct Placement {
    OfficeRole role;
    glm::vec2 position;
  };
  std::vector<Placement> people;
  std::array<OfficeLook, officeRoles> looks;
  // An employee with a knife in his body.
  std::vector<SpriteDraw> stabbed;
  CollisionBox mask{};

  // Only on the floor with the office of the executive.
  struct Office {
    glm::vec2 desk{0, 0};
    CollisionBox deskBounds{};
    SpriteDraw arrow;
    // The biker at the computer, and how he kicks.
    std::vector<SpriteDraw> computer;
    std::vector<SpriteDraw> kick;
    glm::vec2 bagPosition{0, 0};
    std::vector<SpriteDraw> bag;
    // The intruder is the first player, without and with the golf club.
    std::vector<SpriteDraw> legs;
    std::vector<SpriteDraw> walk;
    std::vector<SpriteDraw> walkClub;
    std::vector<SpriteDraw> swing;
    std::vector<SpriteDraw> kneel;
    std::vector<SpriteDraw> stomped;
    SpriteDraw head;
  };
  std::optional<Office> office;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

// Somebody from the telephone company.
struct OfficeWorker {
  OfficeRole role;
  glm::vec2 position;
  glm::vec2 previous;
  f32 direction = 0;
  f32 speed = 0;
  f32 frame = 0;
  // Steps until he turns, and until he looks for the biker again.
  i32 wait = 0;
  i32 check = 0;
  // He has seen the biker and keeps an eye on him from now on.
  bool alert = false;

  struct Body {
    i32 frame = 0;
    bool stabbed = false;
    f32 scaleY = 1;
  };
  std::optional<Body> body;
};

struct Intruder {
  glm::vec2 position;
  glm::vec2 previous;
  glm::vec2 velocity{0, 0};
  f32 direction = 270;
  f32 frame = 0;
  f32 stride = 0;
  // The frame of his blow with the club.
  std::optional<f32> swing;
  f32 scaleY = 1;
};

enum class PhoneRaidPhase : u8 {
  // Nothing keeps the biker here.
  Open,
  // The executive is alive. He begs for his life and then backs away.
  Executive, Plea, Doomed,
  // The computer waits. The biker finds the address in it.
  Desk, Computer, Address,
  // The intruder walks in, listens to the biker and takes a club out of the golf bag.
  Arrival, Warning, Arming, Fight,
  // The end of one of them.
  Revenge, Beaten, Kick, Approach, Mockery, LastKick
};

struct PhoneRaidState {
  PhoneRaidPhase phase = PhoneRaidPhase::Open;
  std::vector<OfficeWorker> people;
  std::optional<Intruder> intruder;
  // The biker has put his cleaver away.
  bool handsFree = false;
  bool bagOpen = false;
  // Steps and frames of the scene.
  i32 wait = 0;
  f32 frame = 0;
  // The first kick has thrown the intruder on his back.
  bool struck = false;
  glm::vec2 kickPlace{0, 0};

  bool arrived() const { return phase >= PhoneRaidPhase::Arrival; }
  // He sits at the computer.
  bool sits() const { return phase >= PhoneRaidPhase::Computer && phase <= PhoneRaidPhase::Arrival; }
  bool kicks() const { return phase >= PhoneRaidPhase::Kick; }
};

class PhoneRaidScene final : public Scene {
public:
  explicit PhoneRaidScene(std::shared_ptr<const PhoneRaidArt> pictures) : art_(std::move(pictures)) {}

  PhoneRaidState raid;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const RoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;
  std::optional<Music> music(const RoomState& state) const override;
  bool stopKnife(const RiderKnife& knife, const SceneWorld& world) override;

private:
  void direct(const SceneWorld& world);
  // He stands behind the desk with the computer.
  bool reachesSeat(const Player& player, const Room& room) const;
  void sitDown(const SceneWorld& world);
  void kick(const SceneWorld& world);
  void stepWorkers(const SceneWorld& world);
  void stepWorker(const SceneWorld& world, OfficeWorker& person);
  std::optional<EnemyHit> stepIntruder(const SceneWorld& world);
  void chase(const SceneWorld& world);
  void beatIntruder(const SceneWorld& world, f32 away);
  void kill(const SceneWorld& world, OfficeWorker& person, f32 direction, bool stabbed);
  void putCleaverAway(const SceneWorld& world);
  void drawIntruder(std::vector<SpriteDraw>& draws, const EffectState& effects) const;

  std::shared_ptr<const PhoneRaidArt> art_;
};

}
