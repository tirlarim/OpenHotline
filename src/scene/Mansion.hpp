#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <array>
#include <optional>
#include <vector>

// The end of the story. The boss waits in the hall of his mansion with two panthers and a bodyguard, and his father
// sits upstairs in front of the balcony.
namespace oh {

// The revolver of the boss in the hands of the player, who cannot do anything else with them.
struct LastGunArt {
  std::vector<SpriteDraw> walk;
  SpriteDraw gun;
  CollisionBox mask{};
};

// The floor of glass sparkles while the view moves over it.
struct Glimmer {
  glm::vec2 position;
  f32 angle;
  f32 frame;
};

struct HallArt {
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

// The panthers, the bodyguard and the boss, in this order. Empty when the player cannot aim at this one any more.
std::optional<glm::vec2> hallTarget(const HallState& hall, usize index);
usize hallTargets(const HallState& hall);

struct BalconyArt {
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

}
