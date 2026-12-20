#pragma once

#include "Biker.hpp"
#include "Bomb.hpp"
#include "ClubOwner.hpp"
#include "GmxScene.hpp"
#include "Hatch.hpp"
#include "Homecoming.hpp"
#include "Hospital.hpp"
#include "Janitors.hpp"
#include "Collision.hpp"
#include "Corpses.hpp"
#include "DanceFloor.hpp"
#include "Delusion.hpp"
#include "Effects.hpp"
#include "Elevator.hpp"
#include "Enemy.hpp"
#include "Hud.hpp"
#include "Ledge.hpp"
#include "Letters.hpp"
#include "Mansion.hpp"
#include "MaskMenu.hpp"
#include "NavigationGrid.hpp"
#include "PhoneRaid.hpp"
#include "Producer.hpp"
#include "Raid.hpp"
#include "Rider.hpp"
#include "Ritual.hpp"
#include "Rooms.hpp"
#include "Sauna.hpp"
#include "Scene.hpp"
#include "Sound.hpp"
#include "Station.hpp"
#include "Story.hpp"
#include "Telephone.hpp"
#include "Wardrobe.hpp"
#include "Water.hpp"

#include <types/types.h>

#include <memory>
#include <span>
#include <string>

namespace oh {

struct DoorDefinition {
  SpriteDraw draw;
  // The obstacle that a locked door makes.
  CollisionBox bounds;
  CollisionBox mask;
  bool horizontal;
  bool solid;
  bool visible;
  // The hinge is at the right or at the lower end.
  bool mirrored = false;
  // Its first move sets off the bomb of the room.
  bool trapped = false;
  // The picture of a door that a card has opened. Other doors keep theirs.
  std::filesystem::path openTexture{};
};

struct DoorState {
  enum class Swinger { None, Player, Enemy };
  enum class EnemyContact { None, Opened, KnockedOut };
  // A door that was almost at rest creaks when it starts to swing.
  static constexpr f32 quietSpeed = 2;

  f32 angle = 0;
  f32 swingSpeed = 0;
  Swinger swinger = Swinger::None;
  // The story opened a door that was locked at first, or locked one that was open.
  bool unlocked = false;
  bool barred = false;
  // Only splinters are left of it.
  bool destroyed = false;

  void step(const DoorDefinition& door, std::span<const CollisionBox> furniture);
  void contactPlayer(const DoorDefinition& door, glm::vec2 position, CollisionBox playerMask);
  // Nothing knocks out somebody sturdy. He always pushes the door away.
  EnemyContact contactEnemy(const DoorDefinition& door, glm::vec2 position, const CollisionShape& shape, bool sturdy = false);
  // A shot pushes the door along its direction.
  void push(const DoorDefinition& door, f32 direction, f32 strength);
  bool locked(const DoorDefinition& door) const { return (door.solid && !unlocked) || barred; }
  CollisionShape shape(const DoorDefinition& door) const;
};

struct Car {
  SpriteDraw bottom;
  std::vector<SpriteDraw> frames;
  CollisionBox boardingBounds;
  std::filesystem::path destination;
  glm::vec2 boardingDirection;
  // The driver gets in only where the door opens. This part is as solid as the rest until the car is ready.
  CollisionBox doorway{};
};

enum class CarPhase { Parked, Boarding, Departing };

struct CarState {
  CarPhase phase = CarPhase::Parked;
  i32 animationSteps = 0;
  f32 departureSteps = 0;

  usize frame() const;
};

struct Stairway {
  std::filesystem::path destination;
  glm::vec2 arrival;
  glm::vec2 direction;
  CollisionBox trigger;
  // How far the same stairs lie from here in the other room.
  glm::vec2 shift;
  // It says GO until the player has taken the stairs for the first time.
  SpriteDraw arrow;
  // After that a gray one marks them.
  std::vector<SpriteDraw> usedArrow;
};

struct BriefcaseDrop {
  glm::vec2 position;
  f32 speed;
  f32 angle;
  f32 spin;
  f32 phase;
};

struct BriefcaseArt {
  SpriteDraw item;
  SpriteDraw arrow;
  CollisionBox mask;
};

struct Dumpster {
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
  SpriteDraw arrow;
  std::vector<SpriteDraw> depositFrames;
  std::vector<SpriteDraw> vomitFrames;
};

struct AlleyEncounter {
  i32 ticks = 0;
  // He was still busy at the dumpster when this step began, so the last step of the pose belongs to it.
  bool deposits = false;

  // The deposit pose starts at frame 1 and advances by 0.5; the lid advances by 0.2.
  bool depositing() const { return ticks < 10; }
  usize lidFrame() const { return static_cast<usize>(ticks / 5); }
};

// Scenery that moves in place, such as fire and laundry.
struct Decoration {
  std::vector<SpriteDraw> frames;
  f32 firstFrame;
  f32 frameSpeed;
  std::optional<glm::vec2> shadow;
  // Steps on the first frame between two runs of the animation.
  f32 pause = 0;
  // A surveillance camera turns from side to side and starts at this step of its tour.
  std::optional<i32> tour = {};
  // The men in front of the second store disappear after the talk with the clerk, and then their victim is dead.
  enum class Scene : u8 { Always, Threat, Murder, ThreatOrMurder };
  Scene scene = Scene::Always;
  // He breathes out smoke at the end of the animation.
  bool smokes = false;
  // It floats in the pool and turns back at its edge.
  struct Drift {
    glm::vec2 velocity;
    CollisionBox area;
  };
  std::optional<Drift> drift = {};
};

// A letter that moves only for a player who is near or has an eye for secrets.
struct HiddenToken {
  usize letter = 0;
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
};

// A dead man with a mask that the player can take.
struct HiddenMask {
  i32 mask;
  // A mask can also lie on the floor.
  std::optional<SpriteDraw> body;
  SpriteDraw head;
  CollisionBox bounds;
  // How far ahead of himself the player reaches for the mask on a body.
  f32 reach = 8;
};

struct SubwayDoor {
  glm::vec2 position;
  bool opens;
};

struct SubwayTrain {
  SpriteDraw draw;
  CollisionBox bounds;
  std::vector<SubwayDoor> doors;
  std::vector<SpriteDraw> frames;
  std::vector<CollisionBox> openObstacles;
  NavigationGrid openNavigation;
};

struct SubwayTrainState {
  i32 ticks = 0;
  bool solid = true;
  bool cleared = false;

  bool controlsLocked() const;
  bool enemiesSpawned() const;
  bool doorsClosing() const;
  usize doorFrame() const;
};

// A window that stops people but not bullets.
// It lets the player in and keeps him from leaving before the mission is done. Nobody else gets past it then either.
struct ExitBarrier {
  CollisionBox bounds;
  // The way out leads up or to the left (-1), or down or to the right (1).
  i32 exit;
  // The way leads to a side.
  bool sideways = false;

  // Somebody has come in and does not stand in the way any more.
  bool behind(const CollisionBox& body) const {
    if (sideways) return exit < 0 ? body.left >= bounds.right : body.right <= bounds.left;
    return exit < 0 ? body.top >= bounds.bottom : body.bottom <= bounds.top;
  }
};

// The part of a room in front of its exit, where the player starts.
struct Street {
  NavigationGrid grid;
  std::vector<bool> cells;

  bool contains(glm::vec2 position) const { return grid.inRegion(cells, position); }
};

struct GlassPanel {
  SpriteDraw intact;
  SpriteDraw broken;
  // Only where something can run over it.
  std::optional<SpriteDraw> crushed;
  CollisionBox bounds;
};

// The player with an enemy as a shield and a gun beside him.
struct ShieldArt {
  std::vector<SpriteDraw> walk;
  // The last barrel of the double-barrelled shotgun and the other one. Other guns have one shot.
  std::vector<SpriteDraw> firstShot;
  std::vector<SpriteDraw> secondShot;
  std::vector<SpriteDraw> snap;
};

// A fish tank that bursts. Its frame stays in the way.
struct Aquarium {
  std::vector<SpriteDraw> intact;
  std::vector<SpriteDraw> broken;
  std::vector<SpriteDraw> water;
  CollisionBox bounds;
};

// The walls of a room after a door was unlocked.
struct OpenedGeometry {
  std::vector<CollisionBox> obstacles;
  NavigationGrid navigation;
};

// The man who explains the game.
struct Speaker {
  glm::vec2 position;
  std::vector<SpriteDraw> frames;
  // Points at whatever he talks about.
  SpriteDraw arrow;
};

struct PaperSheet {
  HomeNote note;
  SpriteDraw sheet;
  CollisionBox bounds;
};

// The answering machine, and the mail of the day: a package with a mask, or papers that lie around.
struct Home {
  std::vector<SpriteDraw> machine;
  SpriteDraw machineOff;
  CollisionBox machineBounds;
  SpriteDraw box;
  std::vector<SpriteDraw> openBox;
  CollisionBox boxBounds;
  std::vector<SpriteDraw> arrow;
  std::vector<PaperSheet> papers;
  // The player holds the phone.
  std::vector<SpriteDraw> call;
};

// The man behind the counter and what he gives away.
struct Shop {
  std::vector<SpriteDraw> clerk;
  // The barkeeper mixes the gift only after the talk.
  std::vector<SpriteDraw> serve;
  f32 clerkSpeed = 0;
  // The direction from him to his customers.
  glm::vec2 front{0, 0};
  // Where the player stands to talk to him.
  CollisionBox counter;
  // A dead man in front of the shop who speaks to everybody that comes near.
  std::optional<glm::vec2> deadMan;
  // The men in front of the second store and their victim, who stays there.
  std::vector<CollisionBox> gang;
  CollisionBox victim{};
  // Empty if he gives nothing away.
  SpriteDraw gift;
  bool givesAway() const { return !gift.texture.empty(); }
  CollisionBox giftBounds;
  // The side of the gift with its arrow.
  glm::vec2 giftSide{0, 0};
  SpriteDraw arrow;
};

struct WalkGeometry {
  std::span<const CollisionBox> obstacles;
  const NavigationGrid& navigation;
};

struct WalkRoomState {
  // In the order of WalkRoom::scenes.
  Scenes scenes;
  std::vector<DoorState> doors;
  std::vector<EnemyState> enemies;
  std::vector<WeaponDrop> weapons;
  std::vector<Bullet> bullets;
  std::vector<WaterDrop> water;
  std::vector<bool> brokenGlass;
  // Nothing but splinters is left of these panels, and nobody has to climb over them.
  std::vector<bool> crushedGlass;
  // Steps since each of the aquariums burst.
  std::vector<std::optional<i32>> aquariumBursts;
  // Empty while the room has its first walls.
  std::shared_ptr<const OpenedGeometry> opened;
  // Tests and trials always play with the same luck.
  static constexpr u32 fixedSeed = 0x4d657472U;
  std::mt19937 random{fixedSeed};
  std::optional<BriefcaseDrop> briefcase;
  std::optional<SubwayTrainState> train;
  std::optional<AlleyEncounter> alley;
  // The hidden letter is no longer in the room.
  bool letterTaken = false;
  // The hidden masks that are no longer in the room.
  UnlockedMasks masksTaken;
  // The player has left this room by its stairs before.
  bool stairsUsed = false;
  // The other floors of the building where nobody is left.
  std::vector<RoomId> clearedFloors;
  // Everybody upstairs is dead, so the player may go home.
  bool missionDone = false;
  // Somebody is still in front of the house, so the player may go out to him.
  bool outsiders = false;
  std::optional<StoryState> story;
  std::optional<ProducerState> producer;
  HatchState hatch;
  std::vector<ElevatorState> elevators;
  HotelState hotel;
  TelephoneState telephone;
  std::optional<BikerState> biker;
  std::optional<RaidState> raid;
  std::optional<ClubOwnerState> owner;
  // The steps that each metal detector still rings.
  std::vector<i32> alarms;
  std::optional<PrisonState> prison;
  std::optional<WardrobeState> wardrobe;
  std::optional<HallState> hall;
  std::optional<BalconyState> balcony;
  std::vector<RiderKnife> knives;
  std::optional<BarState> bar;
  std::optional<HideoutState> hideout;
  std::optional<PhoneRaidState> phoneRaid;
  std::optional<CleanerState> cleaner;
  TerminalState terminal;
  std::optional<JanitorsState> janitors;
  std::optional<RitualState> ritual;
  // The frame of each banner.
  std::vector<f32> banners;
  bool clubTaken = false;
  std::vector<SpotlightState> spotlights;
  std::optional<DelusionState> delusion;
  std::optional<MurderState> murder;
  std::optional<ComaState> coma;
  std::optional<HospitalState> hospital;
  // Empty until the bomb goes off.
  std::optional<BombState> bomb;
  // A mask makes every door kill.
  bool lethalDoors = false;
  // Another one calms the dogs.
  bool tameDogs = false;
  // With a third one every thrown weapon kills.
  bool deadlyThrows = false;
  // A fourth one makes his shots quiet.
  bool quietShots = false;
  // With a fifth one nobody survives a bullet.
  bool sureShots = false;
  // And a sixth one hides him from everybody who stands.
  bool hardToSpot = false;
  EffectState effects;
  // Steps that noise still covers the view.
  i32 noise = 0;
  // The exits that are closed for everybody at the moment.
  std::vector<CollisionBox> shutExits;
  // Steps in which nobody notices the player, because he has just come back to a checkpoint.
  i32 mercy = 0;
  // The last step reached a moment that the game remembers for a retry.
  bool checkpoint = false;
  // What the last step made audible.
  std::vector<Sound> sounds;

  // Noise covers the view, as on a broken television. The sound ends with it.
  bool noisy() const { return noise > 0; }
  void startNoise(i32 steps);
};

struct RandomWeapon {
  glm::vec2 position;
  // Empty for all weapons that need no unlocking.
  std::vector<WeaponKind> kinds;
  i32 depth = 1;
};

struct WalkRoom {
  RoomId id = RoomId::Other;
  GmxScene scenery;
  PixelRect view;
  // For the title of the window. A room without a fixed name has the name of its file.
  std::string_view title() const { return id == RoomId::Other ? std::string_view(file) : roomTitle(id); }
  std::string file;
  glm::vec2 spawn{0, 0};
  PlayerInventory spawnInventory;
  CollisionBox playerMask{-8, -8, 8, 8};
  std::vector<CollisionBox> obstacles;
  std::vector<CollisionBox> furniture;
  // Obstacles that nobody can walk through but that stop no shot, throw, strike or glance.
  std::vector<CollisionBox> lowObstacles;
  // Obstacles that only bullets go through.
  std::vector<CollisionBox> thinWalls;
  std::vector<ExitBarrier> exitBarriers;
  // Stairs that nobody but the player and the dogs may pass, because he could not follow.
  std::vector<CollisionBox> enemyFences;
  std::optional<Street> street;
  std::vector<std::shared_ptr<const SceneArt>> scenes;
  std::vector<DoorDefinition> doors;
  std::vector<GlassPanel> glass;
  std::vector<Aquarium> aquariums;
  std::vector<WeaponDrop> weapons;
  // Places of weapons that are different in every session.
  std::vector<RandomWeapon> randomWeapons;
  std::vector<EnemySpawn> enemies;
  EnemyAssets enemyAssets;
  NavigationGrid navigation;
  // The distance that enemies keep from walls.
  f32 clearance = 0;
  std::vector<SpriteDraw> body;
  std::vector<SpriteDraw> legs;
  // Masks on the head, by mask number.
  std::vector<SpriteDraw> masks;
  // The player pulls a mask over his head. The cover has its own frames for each mask.
  std::vector<SpriteDraw> maskSlip;
  // By mask number. Masks that the player cannot get yet have none.
  std::array<std::vector<SpriteDraw>, maskCount> maskSlipCovers;
  std::vector<SpriteDraw> bagWalk;
  std::vector<SpriteDraw> bagAttack;
  std::vector<SpriteDraw> bagExecution;
  std::array<std::vector<SpriteDraw>, weaponSlots> armedWalks;
  std::array<std::vector<SpriteDraw>, weaponSlots> attacks;
  std::array<std::vector<SpriteDraw>, weaponSlots> executions;
  // The other barrel of the double-barrelled shotgun.
  std::vector<SpriteDraw> secondBarrel;
  // The player with somebody from the police below him. Only fists and the drill have the victim in their pictures.
  std::vector<SpriteDraw> policeBash;
  std::vector<SpriteDraw> policeDrill;
  // The small knife in a hand that is ready to throw.
  SpriteDraw heldKnife;
  // By weapon slot. Only guns for one hand have them.
  std::array<ShieldArt, weaponSlots> shields;
  // The player kills somebody on his feet, and somebody who crawls.
  std::vector<SpriteDraw> throat;
  std::vector<SpriteDraw> snap;
  std::vector<SpriteDraw> bullet;
  std::vector<SpriteDraw> water;
  // Blunt from behind and from the front, cut, shotgun, rifle, eaten by a dog, torn by a bomb, run over by a van, and with a knife.
  std::array<std::vector<SpriteDraw>, 9> deathFrames;
  std::optional<Car> car;
  // Only where the biker is the player.
  std::optional<RiderArt> rider;
  std::optional<Bike> bike;
  std::optional<BarArt> bar;
  std::optional<HideoutArt> hideout;
  std::optional<PhoneRaidArt> phoneRaid;
  std::optional<CleanerArt> cleaner;
  std::optional<TerminalArt> terminal;
  std::optional<JanitorsArt> janitors;
  std::optional<Ritual> ritual;
  std::vector<Banner> banners;
  // A floor can have two stairways that lead to the same other floor.
  std::vector<Stairway> stairs;
  std::optional<BriefcaseArt> briefcaseArt;
  std::optional<SubwayTrain> train;
  std::optional<Dumpster> dumpster;
  std::vector<Decoration> decorations;
  std::optional<HiddenToken> token;
  std::vector<HiddenMask> hiddenMasks;
  std::vector<RoomLight> lights;
  std::optional<Speaker> speaker;
  std::optional<Home> home;
  std::optional<ProducerArt> producer;
  std::optional<BombArt> bomb;
  std::optional<Hatch> hatch;
  std::optional<Crocodile> crocodile;
  std::vector<Elevator> elevators;
  std::optional<Ledge> ledge;
  std::optional<Janitor> janitor;
  std::optional<AxeCase> axeCase;
  std::optional<Telephone> telephone;
  std::optional<BikerArt> biker;
  std::optional<GolfBag> golfBag;
  std::optional<DanceFloor> danceFloor;
  std::optional<Delusion> delusion;
  std::optional<RaidArt> raid;
  std::optional<Steam> steam;
  std::optional<ClubOwnerArt> owner;
  std::vector<MetalDetector> detectors;
  std::optional<Prison> prison;
  std::optional<Wardrobe> wardrobe;
  std::optional<HallArt> hall;
  std::optional<BalconyArt> balcony;
  std::optional<LastGunArt> lastGun;
  std::optional<KitchenCorpse> kitchenCorpse;
  std::optional<DeadTable> deadTable;
  std::optional<Murderer> murderer;
  std::optional<ComaArt> coma;
  std::optional<HospitalArt> hospital;
  std::optional<Shop> shop;
  // Covers the whole view now and then in the store and at the end of Deadline.
  std::vector<SpriteDraw> noise;
  EffectArt effectArt;
  HudArt hudArt;
  // The room has the pulsing GMX gradient behind its tiles.
  bool gradient = false;
  // The gradient is white and yellow, as in the hospital.
  bool brightGradient = false;

  WalkGeometry geometry(const WalkRoomState& state) const;
  // Call this after a door was unlocked or locked, or after a gate was opened.
  void updateGeometry(WalkRoomState& state) const;
  bool low(const CollisionBox& obstacle) const;
  // The room with the cabins of its elevators, which can lie past its edge.
  CollisionBox area() const;
  // Where people can walk and shoot. It reaches past the edge of the room to a car that is parked outside.
  CollisionBox ground() const;
  // The landing of the stairs that lead back to the previous room, next to the place where the player left it.
  glm::vec2 arrivalFrom(const std::filesystem::path& previous, glm::vec2 left = {0, 0}) const;
};

WalkRoom loadWalkRoom(const std::filesystem::path& path);

}
