#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"

#include <types/types.h>

#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// The end of the story. The boss waits in the hall of his mansion with two panthers and a bodyguard, and his father
// sits upstairs in front of the balcony.
namespace oh {

// The floor of glass sparkles while the view moves over it.
struct Glimmer {
  glm::vec2 position;
  f32 angle;
  f32 frame;
};

struct HallArt final : SceneArt {
  glm::vec2 boss{0, 0};
  std::vector<SpriteDraw> idle;
  std::vector<SpriteDraw> draw;
  std::vector<SpriteDraw> shoot;
  std::vector<SpriteDraw> reload;
  std::vector<SpriteDraw> hit;
  std::vector<SpriteDraw> shootOne;
  std::vector<SpriteDraw> reloadOne;
  std::vector<SpriteDraw> hitAgain;
  std::vector<SpriteDraw> die;
  CollisionBox bothGunsMask{};
  CollisionBox oneGunMask{};
  // He pushes it back when he rises.
  SpriteDraw chair;
  CollisionBox chairBounds{};

  std::vector<glm::vec2> panthers;
  std::vector<SpriteDraw> sit;
  std::vector<SpriteDraw> walk;
  std::vector<SpriteDraw> run;
  std::vector<SpriteDraw> strikeBack;
  std::vector<SpriteDraw> bite;
  std::vector<SpriteDraw> dead;

  glm::vec2 bodyguard{0, 0};
  std::vector<SpriteDraw> guard;
  std::vector<SpriteDraw> guardThrow;
  std::vector<SpriteDraw> guardLegs;
  SpriteDraw guardDown;
  std::vector<SpriteDraw> guardTurn;
  std::vector<SpriteDraw> guardCrawl;
  // The player on top of her, twice.
  std::vector<SpriteDraw> choke;
  std::vector<SpriteDraw> bash;
  SpriteDraw guardDead;
  CollisionBox guardMask{};
  SpriteDraw knife;
  CollisionBox knifeMask{};
  // Only these stop her knife. It flies over everything else in the hall.
  std::vector<CollisionBox> walls;

  std::vector<SpriteDraw> phone;
  CollisionBox phoneBounds{};
  std::vector<SpriteDraw> call;
  SpriteDraw arrow;
  // Panthers and the bodyguard look over the pool and run through it.
  CollisionBox pool{};
  std::vector<SpriteDraw> glimmer;
  std::vector<Glimmer> glimmers;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

// The story of the hall, in its order.
enum class HallPhase : u8 {
  // The player walks in, lets go of his weapon and stops in front of the desk.
  Entry, Walk, Greeting,
  Panthers, Challenge, Bodyguard,
  // She is down, crawls away and is beaten to death.
  Choke, Crawl, Bash,
  Impressed, Boss, Despair, Suicide,
  // Nothing happens for a while, and then the telephone rings.
  Silence, Ringing, Call, GunLeft, Armed
};

enum class PantherPose : u8 { Sit, Walk, Run, StrikeBack, Bite, Dead };

struct Panther {
  glm::vec2 position;
  glm::vec2 previous;
  PantherPose pose = PantherPose::Sit;
  f32 direction = 270;
  f32 angle = 0;
  f32 speed = 0;
  f32 frame = 0;
  // One look around with the tail, and the steps until the next one.
  bool restless = false;
  i32 rest = 60;
  // He walks for two seconds before he runs.
  bool awake = false;
  i32 wait = 120;
  bool wounded = false;
};

enum class GuardPose : u8 { Stand, Throw, Strike, Down };

struct Bodyguard {
  glm::vec2 position;
  glm::vec2 previous;
  GuardPose pose = GuardPose::Stand;
  f32 direction = 270;
  f32 speed = 0;
  f32 frame = 0;
  f32 stride = 0;
  i32 wait = 40;
  // She lies on her belly and crawls.
  bool crawls = false;
};

struct ThrownKnife {
  glm::vec2 position;
  glm::vec2 previous;
  f32 direction;
  bool flies = true;
};

enum class BossPose : u8 { Idle, Draw, Shoot, Reload, Hit, ShootOne, ReloadOne, HitAgain, Die };

// It slides over the floor from the hand that has dropped it.
struct Revolver {
  glm::vec2 position;
  glm::vec2 previous;
  f32 direction;
  f32 angle;
  f32 spin;
  f32 speed = 1;
};

struct HallState {
  HallPhase phase = HallPhase::Entry;
  // Steps until the next thing happens in this phase.
  i32 wait = 60;

  glm::vec2 boss;
  glm::vec2 previousBoss;
  // How far he still pushes himself back from the desk.
  f32 push = 0;
  f32 chairShift = 0;
  BossPose pose = BossPose::Idle;
  f32 frame = 0;
  f32 angle = 0;
  i32 ammo = 60;
  i32 rest = 200;
  bool shotHimself = false;

  std::vector<Panther> panthers;
  Bodyguard guard;
  std::vector<ThrownKnife> knives;
  // Where the player stood before he threw himself at her.
  glm::vec2 place{0, 0};
  // The clicks that she still survives.
  i32 energy = 0;

  std::optional<Revolver> revolver;
  i32 clock = 0;
  i32 ringSteps = 0;
  i32 callSteps = 0;

  // The player has got off her, but the animation goes on for a moment.
  bool chokes() const { return phase == HallPhase::Choke && guard.frame < 33; }
  bool hidesPlayer() const { return chokes() || phase == HallPhase::Bash; }
  // The telephone gets all attention at first.
  bool looksAtPhone() const { return phase == HallPhase::Ringing && wait > 0; }
  bool holdsPlayer() const {
    return phase == HallPhase::Walk || phase == HallPhase::Greeting || phase == HallPhase::Challenge || hidesPlayer() || phase == HallPhase::Impressed ||
           phase == HallPhase::Despair || phase == HallPhase::Suicide || phase == HallPhase::Call || looksAtPhone();
  }
  // The player only walks.
  bool calm() const { return holdsPlayer() || phase == HallPhase::Ringing; }
};

// The revolver of the boss slides until a wall stops it.
void slideRevolver(Revolver& gun, const WalkRoom& room, const WalkRoomState& state);

class HallScene final : public Scene {
public:
  explicit HallScene(std::shared_ptr<const HallArt> pictures) : art_(std::move(pictures)) {}

  HallState hall;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void reshape(RoomShape& shape) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;
  std::optional<Music> music(const WalkRoomState& state) const override;
  // The panthers, the bodyguard and the boss, in this order.
  std::vector<std::optional<glm::vec2>> targets() const override;

private:
  void act(const SceneWorld& world);
  // The player walks up to the desk.
  void walkIn(const SceneWorld& world);
  void stepPanthers(const SceneWorld& world);
  bool eat(const SceneWorld& world, Panther& panther) const;
  void lookAround(const SceneWorld& world, Panther& panther) const;
  void strikeBack(const SceneWorld& world, Panther& panther) const;
  bool hunt(const SceneWorld& world, Panther& panther) const;
  void takeStrike(const SceneWorld& world, Panther& panther) const;
  void bite(const SceneWorld& world, Panther& panther) const;
  void stepBodyguard(const SceneWorld& world);
  void stepFallenGuard(const SceneWorld& world);
  void attack(const SceneWorld& world);
  void throwKnife(const SceneWorld& world);
  void stepKnives(const SceneWorld& world);
  void chokeBodyguard(const SceneWorld& world);
  void crawlBodyguard(const SceneWorld& world);
  void beatBodyguard(const SceneWorld& world, bool pressed);
  void stepBoss(const SceneWorld& world);
  void drawBoss(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const;
  void drawGuard(std::vector<SpriteDraw>& draws) const;
  void pushBack(const SceneWorld& world);
  void dropGun(const SceneWorld& world);
  void endBoss(const SceneWorld& world);
  bool reachesGun(const Player& player) const;
  bool takeGun(const SceneWorld& world);
  bool clear(const SceneWorld& world, glm::vec2 from, glm::vec2 to) const;
  void returnWeapons(const SceneWorld& world);
  void goOn(const SceneWorld& world) const;

  std::shared_ptr<const HallArt> art_;
};

struct BalconyArt final : SceneArt {
  glm::vec2 oldMan{0, 0};
  std::vector<SpriteDraw> talk;
  std::vector<SpriteDraw> death;
  CollisionBox mask{};
  std::vector<SpriteDraw> shot;
  std::vector<SpriteDraw> throwMask;
  // The mask in his hand, by mask number.
  std::vector<SpriteDraw> masks;
  std::vector<SpriteDraw> ending;
  std::vector<SpriteDraw> smoke;
  std::array<std::vector<SpriteDraw>, 3> photo;

  xyz::polymorphic<Scene> start(WalkRoomState& state) const override;
  void depths(std::vector<i32>& depths) const override;
};

enum class BalconyPhase : u8 { Entry, Approach, Talk, Aim, Railing, Mask, Smoke };

struct BalconyState {
  BalconyPhase phase = BalconyPhase::Entry;
  i32 wait = 0;
  f32 frame = 0;
  f32 talkFrame = 0;
  // The frames of his death.
  std::optional<f32> death;
  bool maskThrown = false;
  // Two clouds of smoke, by their frames.
  std::array<std::optional<f32>, 2> smoke;
  std::optional<Revolver> revolver;
  // The bullet on its way to the old man.
  std::optional<glm::vec2> bullet;

  struct Photo {
    glm::vec2 position;
    glm::vec2 previous;
    f32 turn = 180;
    f32 direction = 90;
    // How far it has risen above this place.
    f32 lift = 0;
    usize flip = 0;
    f32 frame = 0;
    i32 steps = 0;
  };
  std::optional<Photo> photo;

  bool holdsPlayer() const { return phase != BalconyPhase::Entry; }
  // The picture fades to the credits.
  bool over() const { return photo && photo->steps >= 450; }
};

class BalconyScene final : public Scene {
public:
  explicit BalconyScene(std::shared_ptr<const BalconyArt> pictures) : art_(std::move(pictures)) {}

  BalconyState balcony;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void hold(SceneHold& hold, const SceneFacts& facts) const override;
  void report(Progress& progress, const WalkRoomState& state) const override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  std::optional<PlayerPose> playerPose(const SceneFacts& facts) const override;
  void blend(const Scene& previous, f32 amount) override;
  std::optional<Music> music(const WalkRoomState& state) const override;

private:
  void act(const SceneWorld& world);
  // The player walks up to the old man and later to the railing.
  void walk(const SceneWorld& world);
  void flyBullet(const SceneWorld& world);
  void flyPhoto(const SceneWorld& world);

  std::shared_ptr<const BalconyArt> art_;
};

}
