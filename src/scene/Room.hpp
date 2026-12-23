#pragma once
#include "GmxScene.hpp"
#include "Collision.hpp"
#include "CollisionWorld.hpp"
#include "DanceFloor.hpp"
#include "Decoration.hpp"
#include "Effects.hpp"
#include "Elevator.hpp"
#include "Enemy.hpp"
#include "Hud.hpp"
#include "Letters.hpp"
#include "MaskMenu.hpp"
#include "NavigationGrid.hpp"
#include "Rider.hpp"
#include "Rooms.hpp"
#include "Sauna.hpp"
#include "Scene.hpp"
#include "Sound.hpp"
#include "Story.hpp"
#include "Water.hpp"
#include <types/types.h>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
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
  void contactPlayer(const DoorDefinition& door, glm::vec2 position, const CollisionShape& body);
  // Nothing knocks out somebody sturdy. He always pushes the door away.
  EnemyContact contactEnemy(const DoorDefinition& door, glm::vec2 position, const CollisionShape& shape, bool sturdy = false);
  // A shot pushes the door along its direction.
  void push(const DoorDefinition& door, f32 direction, f32 strength);
  bool locked(const DoorDefinition& door) const { return (door.solid && !unlocked) || barred; }
  CollisionShape shape(const DoorDefinition& door) const;
};

// The place that a car really takes. It can stand at an angle in the box that stops people.
struct CarBody {
  CollisionBox bounds;
  CollisionShape shape;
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

// A way out of the room. It lets the player in and keeps him from leaving before the mission is done. Nobody else gets past it then either.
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

// A window that stops people but not bullets.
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

// An obstacle at an angle that is no right angle. The lists of the room keep the box around it, and the queries test the shape.
struct TurnedObstacle {
  CollisionBox bounds;
  CollisionShape shape;
};

// The walls of a room after a door was unlocked.
struct OpenedGeometry {
  std::vector<CollisionBox> obstacles;
  CollisionWorld collisions;
  NavigationGrid navigation;
};

// The revolver of the last boss in the hands of the player, who cannot do anything else with them.
struct LastGunArt {
  std::vector<SpriteDraw> walk;
  SpriteDraw gun;
  CollisionBox mask{};
};

// At night a room is black and full of dust. At dusk it is half as bright. In a coma the darkness lets some light through.
enum class Darkness : u8 { Night, Dusk, Coma };

struct RoomGeometry {
  std::span<const CollisionBox> obstacles;
  // The same obstacles, in the order of the span, for the queries.
  const CollisionWorld& collisions;
  const NavigationGrid& navigation;
};

struct RoomState {
  // In the order of Room::scenes.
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
  // How the player fell in the last room.
  std::optional<Fallen> fallen;
  std::vector<ElevatorState> elevators;
  std::vector<RiderKnife> knives;
  // The frame of each banner.
  std::vector<f32> banners;
  std::vector<SpotlightState> spotlights;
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

struct Room {
  RoomId id = RoomId::Other;
  GmxScene scenery;
  // Of everything that is drawn between the parts of the scenery. The renderer makes a layer for each of them.
  std::set<i32, std::greater<>> depths;
  PixelRect view;
  // For the title of the window. A room without a fixed name has the name of its file.
  std::string_view title() const { return id == RoomId::Other ? std::string_view(file) : roomTitle(id); }
  std::string file;
  glm::vec2 spawn{0, 0};
  PlayerInventory spawnInventory;
  // Where a player stands who has climbed in through a hatch.
  std::optional<glm::vec2> ladder;
  CollisionBox playerMask{-8, -8, 8, 8};
  std::vector<CollisionBox> obstacles;
  std::vector<TurnedObstacle> turnedObstacles;
  // The obstacles for the queries. Call rebuildCollisions after a change of the obstacles.
  CollisionWorld collisions;
  std::vector<CollisionBox> furniture;
  // Obstacles that nobody can walk through but that stop no shot, throw, strike or glance.
  std::vector<CollisionBox> lowObstacles;
  // The source has the cars among them, and bullets and thrown weapons went through. Here the body of a car stops both, and
  // nobody shoots at a player behind it.
  std::vector<CarBody> carBodies;
  // Some of them can be pushed up or down.
  std::vector<CollisionBox> slidingFurniture;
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
  // What collides in every frame of an execution, by the name of its image. It turns with the body.
  std::map<std::filesystem::path, CollisionBox> executionMasks;
  std::vector<SpriteDraw> bullet;
  std::vector<SpriteDraw> water;
  // Blunt from behind and from the front, cut, shotgun, rifle, eaten by a dog, torn by a bomb, run over by a van, and with a knife.
  std::array<std::vector<SpriteDraw>, 9> deathFrames;
  std::optional<Car> car;
  // Only where the biker is the player.
  std::optional<RiderArt> rider;
  std::optional<Bike> bike;
  std::vector<Banner> banners;
  // A floor can have two stairways that lead to the same other floor.
  std::vector<Stairway> stairs;
  // The shadows of objShadowH and objShadowV lie on the steps. The player walks slower on them.
  std::vector<CollisionBox> stairShadows;
  std::optional<BriefcaseArt> briefcaseArt;
  std::vector<Decoration> decorations;
  std::optional<HiddenToken> token;
  std::vector<HiddenMask> hiddenMasks;
  std::vector<RoomLight> lights;
  std::vector<Elevator> elevators;
  std::optional<DanceFloor> danceFloor;
  std::optional<Steam> steam;
  std::optional<LastGunArt> lastGun;
  EffectArt effectArt;
  HudArt hudArt;
  // The room has the pulsing GMX gradient behind its tiles.
  bool gradient = false;
  // The gradient is white and yellow, as in the hospital.
  bool brightGradient = false;
  // What kind of night covers a room with lights.
  Darkness darkness = Darkness::Night;
  // The player can see everything twice here.
  bool dizzy = false;

  RoomGeometry geometry(const RoomState& state) const;
  // Call this after a door was unlocked or locked, or after a gate was opened.
  void updateGeometry(RoomState& state) const;
  void rebuildCollisions() { collisions = CollisionWorld(obstacles, turnedShapes()); }
  // The turned shape of each obstacle in the order of the list, or nothing for an upright box.
  std::vector<std::optional<CollisionShape>> turnedShapes(std::span<const CollisionBox> list) const;
  std::vector<std::optional<CollisionShape>> turnedShapes() const { return turnedShapes(obstacles); }
  // Opens every door that is still locked.
  void unlockDoors(RoomState& state) const;
  // Closes or opens all doors.
  void barDoors(RoomState& state, bool barred) const;
  bool low(const CollisionBox& obstacle) const;
  // Whether this obstacle is in the way of something that flies or strikes at this place.
  bool obstructs(const CollisionBox& obstacle, const CollisionShape& shape) const;
  // The room with the cabins of its elevators, which can lie past its edge.
  CollisionBox area() const;
  // Where people can walk and shoot. It reaches past the edge of the room to a car that is parked outside.
  CollisionBox ground() const;
  // The landing of the stairs that lead back to the previous room, next to the place where the player left it.
  glm::vec2 arrivalFrom(const std::filesystem::path& previous, glm::vec2 left = {0, 0}) const;
};

Room loadRoom(const std::filesystem::path& path);

}
