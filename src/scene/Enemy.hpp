#pragma once
#include "Collision.hpp"
#include "GmxScene.hpp"
#include <types/types.h>
#include <array>
#include <optional>
#include <random>

namespace oh {

// A gunman wanders about. A guard walks along the walls. A sentry keeps his place. An ambusher kneels
// behind a barricade and rises to shoot. A doorman stands at a door. The guests of the hotel only give up. A brute
// has fists that kill, and only bullets stop him. Two guests of the club sit with a bottle or talk on the phone. An
// officer of the police is nobody's victim, see Raid.hpp. The chief of the police fires two guns, see Station.hpp.
enum class EnemyKind { Pee, Smoke, Mobile, Stationary, Briefcase, Unarmed, Hobo, Gunman, Guard, Sentry, Sitting, Dog, Ambusher, Doorman, Waiter, EatingGuest, CallingGuest, ToiletGuest, Brute, Drinking, Phoning, Officer, Chief };
enum class EnemySprite {
  Pee, Smoke, Club, Pipe, Bat, Knife, Briefcase, Unarmed, KnockedOut,
  AttackClub, AttackPipe, AttackBat, AttackKnife,
  SearchClub, SearchPipe, SearchBat, SearchKnife,
  BackBlunt, FrontBlunt, BackCut, BackBashed, BluntKill, FrontSlit, SubwayDead, BackShotgun, FrontShotgun, BackRifle, FrontRifle, BackSnapped, GroundScalded, DeadScalded, GroundPierced, DeadPierced, Hewn, BackSlashed, GroundImpaled, BackImpaled, FrontImpaled,
  Crawl, BackThroat, FrontSnap, BackCracked, BackVomit, BackJerk, BackHeadshot,
  Rifle, Shotgun, DoubleBarrel, Pistol, SearchRifle, SearchShotgun, SearchDoubleBarrel, SearchPistol, Sit, Rise,
  HoboBat, HoboUnarmed, HoboAttack, HoboKnockedOut, HoboBashed, HoboGround,
  Dog, DogEat, DogShot, DogBlunt, DogCut, Kneel, KneelAim,
  Doorman, WaiterBottle, WaiterTray, WaiterGun, WaiterShotgun, WaiterRifle, EatingGuest, EatingSurrender, EatingDead,
  CallingGuest, CallingSurrender, CallingDead, ToiletGuest, ToiletSurrender, ToiletDead, ToiletBeheaded,
  Brute, BruteAttack, BruteSearch, BruteDying, BruteDead, Drinking, Phoning, BackDrilled,
  Officer, OfficerDown, GiveUp,
  PoliceRifle, PoliceShotgun, PoliceStick, PoliceUnarmed, PoliceAttack, PoliceSearchRifle, PoliceSearchShotgun, PoliceSearchStick, PoliceDown,
  PoliceBackBlunt, PoliceFrontBlunt, PoliceBackShotgun, PoliceFrontShotgun, PoliceBackRifle, PoliceFrontRifle, PoliceBluntKill, PoliceBashed, PoliceDrilled,
  Inspector, InspectorAttack, InspectorSearch, InspectorDying, InspectorDead, ChiefTalk, ChiefArm, ChiefShoot, ChiefDying, ChiefDead, Count
};
// The values are the frames of sprWeapons.
enum class WeaponKind : i32 { None = -1, Rifle = 0, Shotgun = 1, Club = 2, Pipe = 3, Bat = 4, Knife = 5, DoubleBarrel = 6, Pistol = 7, Uzi = 9, SubmachineGun = 12, Cue = 13, BrokenCue = 14, Axe = 15, NightStick = 16, Crowbar = 17, Trophy = 20, Drill = 21, Pan = 22, BoilingPot = 23, Pot = 24, SilencedUzi = 25, ThrowingKnife = 34 };
constexpr bool isGun(WeaponKind weapon) {
  return weapon == WeaponKind::Rifle || weapon == WeaponKind::Shotgun || weapon == WeaponKind::DoubleBarrel || weapon == WeaponKind::Pistol ||
         weapon == WeaponKind::Uzi || weapon == WeaponKind::SubmachineGun || weapon == WeaponKind::SilencedUzi;
}
// The shots in a full gun.
constexpr i32 magazine(WeaponKind weapon) {
  return weapon == WeaponKind::Rifle ? 24 : weapon == WeaponKind::Shotgun ? 6 : weapon == WeaponKind::DoubleBarrel ? 2 :
         weapon == WeaponKind::Pistol ? 13 : weapon == WeaponKind::Uzi || weapon == WeaponKind::SilencedUzi ? 30 :
         weapon == WeaponKind::SubmachineGun ? 32 : 0;
}
// The pistol and one of the Uzis have a silencer, so nobody comes to look where they were fired.
constexpr bool isLoud(WeaponKind weapon) { return weapon != WeaponKind::Pistol && weapon != WeaponKind::SilencedUzi; }
// These guns leave a hand free for a human shield.
constexpr bool oneHanded(WeaponKind weapon) {
  return weapon == WeaponKind::DoubleBarrel || weapon == WeaponKind::Pistol || weapon == WeaponKind::Uzi || weapon == WeaponKind::SubmachineGun;
}
// Enemies know only the first weapons and leave everything else on the floor.
constexpr bool enemiesUse(WeaponKind weapon) { return weapon <= WeaponKind::Pistol; }
// Empty hands and twenty-two weapons without gaps.
constexpr usize weaponSlot(WeaponKind weapon) {
  if (weapon == WeaponKind::Trophy) return 21;
  if (weapon == WeaponKind::ThrowingKnife) return 22;
  const auto skipped = weapon >= WeaponKind::Drill ? 6 : weapon >= WeaponKind::SubmachineGun ? 3 : weapon >= WeaponKind::Uzi ? 1 : 0;
  return static_cast<usize>(static_cast<i32>(weapon) + 1 - skipped);
}
inline constexpr usize weaponSlots = 23;

struct PlayerInventory {
  WeaponKind weapon = WeaponKind::None;
  i32 ammo = 0;
  bool briefcase = false;
  // The player has read or heard the order for the mission.
  bool order = false;
  // The player carries the revolver of the last boss.
  bool lastGun = false;
  // What the biker has left to throw.
  i32 knives = 0;
  // The biker has read the files on the computer of the janitors.
  bool files = false;

  bool unarmed() const { return weapon == WeaponKind::None && !briefcase && !lastGun; }
};

enum class EnemyMode { Idle, Patrol, Standby, Charge, Navigate, Search, Return, SeekWeapon, Flee, Aim, Rise, Eat, Surrender };

struct EnemySpawn {
  EnemyKind kind;
  glm::vec2 position;
  std::optional<f32> direction;
  // The gun of a guard or a sentry.
  WeaponKind weapon = WeaponKind::Rifle;
  // A waiter carries a tray instead of a bottle.
  bool tray = false;
  // He works at the police station. A brute in this uniform is an inspector.
  bool police = false;
};

struct EnemyArt {
  std::vector<SpriteDraw> frames;
  CollisionBox mask{};
  bool legs = false;
};

struct EnemyAssets {
  std::array<EnemyArt, static_cast<usize>(EnemySprite::Count)> actors;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> hoboLegs;
  std::vector<SpriteDraw> waiterLegs;
  std::vector<SpriteDraw> bruteLegs;
  std::vector<SpriteDraw> kneelingLegs;
  std::vector<SpriteDraw> drinkingLegs;
  std::vector<SpriteDraw> policeLegs;
  std::vector<SpriteDraw> hoboBash;
  SpriteDraw hoboArrow;
  std::vector<SpriteDraw> weapons;
  CollisionBox weaponMask{};
  CollisionBox bulletMask{};
  CollisionBox waterMask{};
  std::array<CollisionBox, weaponSlots> weaponHitMasks{};

  const EnemyArt& art(EnemySprite sprite) const { return actors[static_cast<usize>(sprite)]; }
};

struct EnemyState {
  EnemyKind kind;
  glm::vec2 position;
  glm::vec2 spawn;
  f32 direction = 0;
  f32 startDirection = 0;
  f32 speed = 0;
  f32 frame = 0;
  WeaponKind weapon = WeaponKind::None;
  i32 ammo = 0;
  // The player has held this weapon before.
  bool usedWeapon = false;
  // Rami has put a third more rounds into his gun.
  bool moreRounds = false;
  i32 checkDelay = 0;
  i32 alertDelay = -1;
  i32 smokeDelay = 0;
  f32 recovery = 0;
  i32 attackReload = 0;
  // Steps until a gunman changes his direction.
  i32 turnDelay = 0;
  // The flash and the recoil of the last shot.
  f32 light = 0;
  f32 recoil = 0;
  f32 scaleY = 1;
  EnemyMode mode = EnemyMode::Idle;
  glm::vec2 pathGoal{0, 0};
  std::vector<glm::vec2> path;
  usize waypoint = 0;
  bool attacking = false;
  bool knockedOut = false;
  bool active = true;
  bool executing = false;
  bool bled = false;
  bool tray = false;
  bool police = false;
  // A bullet has hit him already. The next one kills.
  bool wounded = false;
  // The bullets in a brute, the blood that is left, and the steps until he bleeds and walks again.
  i32 hits = 0;
  f32 blood = 120;
  i32 numbness = 0;
  bool blasted = false;
  // The speed on a path. Only dogs run faster than others.
  f32 pathSpeed = 2;
  // A dog walks straight on to find a wall, or goes around the end of one. It counts the degrees of these turns.
  bool seeksWall = false;
  bool rounding = false;
  i32 turned = 0;
  // Steps that a dying body still moves. Negative before the first one.
  i32 life = -1;
  std::optional<EnemySprite> corpse;

  EnemySprite sprite() const;
  bool alerted() const { return mode == EnemyMode::Charge || mode == EnemyMode::Navigate || mode == EnemyMode::Aim; }
};

struct WeaponDrop {
  WeaponKind kind;
  glm::vec2 position;
  f32 direction;
  f32 speed;
  f32 angle;
  f32 spin;
  f32 scaleY;
  i32 ammo;
  // It lies where the room has placed a random weapon.
  bool untouched = false;
  // Furniture hides what falls under it. Weapons that the room has laid out lie on top of it.
  i32 depth = 1;
  // The player has held it before.
  bool used = false;
};

// One bullet or pellet in flight.
struct Bullet {
  glm::vec2 position;
  glm::vec2 previous;
  glm::vec2 origin;
  f32 direction;
  f32 speed;
  // An enemy fired it.
  bool hostile = false;
  // It is inside a thin wall, and the place where it entered the last one.
  bool inWall = false;
  std::optional<glm::vec2> entry;
  // An officer fired it at somebody else.
  bool police = false;
};

// The bullets that hit the player in one step.
struct BulletHit {
  i32 bullets;
  f32 direction;
};

struct Room;
struct RoomState;
struct DoorState;
class MissionScore;

// An enemy on his feet. The briefcase carrier, the hobo, the ambusher and the staff and the guests of the hotel do not
// inherit objEnemy and have their own rules.
bool combatTarget(const EnemyState& enemy);

// The player can aim at him, also at an ambusher behind his barricade.
bool lockTarget(const EnemyState& enemy);

// Only bullets kill the waiters and the guests of the hotel.
bool isGuest(EnemyKind kind);

// Somebody with a weapon or a dog sees the player and comes for him. Whoever aims over the furniture or follows his trail
// does not count.
bool charged(const RoomState& state);

// The factor of every award: 1, and 1 more for everybody who hunts the player, but not for brutes and the chief. The source
// counts it once in a step, so take it before the first victim falls: everybody who falls in one step has the same factor.
i32 exposureFactor(const RoomState& state);

struct EnemyHit {
  WeaponKind weapon;
  glm::vec2 attacker;
  // The index of the dog that bites.
  std::optional<usize> dog = {};
};

WeaponDrop spawnWeaponDrop(WeaponKind kind, glm::vec2 position, f32 direction, f32 speed,
                           i32 ammo, std::mt19937& random);
bool combatLineClear(const Room& room, const RoomState& state, glm::vec2 from, glm::vec2 to);
// Lethal fists kill like a blunt weapon. Returns the weapon in the hands after the strike, because a cue breaks.
WeaponKind playerMelee(const Room& room, glm::vec2 player, f32 direction, PlayerInventory inventory,
                 RoomState& state, MissionScore& score, bool lethalFists = false);
// The three closest guards come to look where the player has fired.
void hearShot(const Room& room, glm::vec2 player, RoomState& state);
// The bullets of the enemies pass a player who is not exposed. Whoever sees a victim of his own shots through a thin wall
// still learns where he is.
std::optional<BulletHit> stepBullets(const Room& room, std::optional<glm::vec2> player,
                                     RoomState& state, MissionScore& score, bool exposed = true);
// An enemy who has not picked up a weapon yet leaves the idle weapon.
void dropEnemyWeapon(EnemyState& enemy, std::vector<WeaponDrop>& weapons, std::mt19937& random,
                     f32 direction, f32 speed, WeaponKind idleWeapon = WeaponKind::Knife);
// Leaves a body that slides in the direction of the hit.
void killEnemy(EnemyState& enemy, EnemySprite sprite, i32 frame, f32 direction, f32 speed);
// Grabs an enemy on his feet. He lets go of his weapon, or a thief keeps it and gets it back here.
PlayerInventory seizeEnemy(EnemyState& enemy, RoomState& state, bool steal = false);
void finishEnemy(EnemyState& enemy, PlayerInventory inventory, RoomState& state, MissionScore& score);

EnemyState spawnEnemy(const EnemySpawn& spawn, std::mt19937& random);
std::optional<EnemyHit> stepEnemies(const Room& room, std::optional<glm::vec2> player,
                                  RoomState& state, MissionScore& score, bool lethal = true);

}
