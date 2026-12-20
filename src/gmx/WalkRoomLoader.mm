#include "AtlasIndex.hpp"
#include "Catalog.hpp"
#include "SceneLoader.hpp"
#include "errors/RuntimeError.hpp"

#include "scene/Angles.hpp"
#include "scene/Palette.hpp"
#include "scene/WalkRoom.hpp"

#include <glm/trigonometric.hpp>

#import <AppKit/NSColor.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <span>
#include <tuple>
#include <utility>

namespace oh {
namespace {

using namespace gmx;

struct ActorArt {
  EnemySprite actor;
  std::string_view object;
  std::string_view sprite;
  bool legs;
};

constexpr std::array enemyArt{
    ActorArt{EnemySprite::Pee, "objEnemyIdlePee", "sprEIdlePee", false},
    ActorArt{EnemySprite::Smoke, "objEnemyIdleSmoke", "sprEIdleSmoke", false},
    ActorArt{EnemySprite::Club, "objEnemyMelee", "sprEWalkClub", true},
    ActorArt{EnemySprite::Pipe, "objEnemyMelee", "sprEWalkPipe", true},
    ActorArt{EnemySprite::Bat, "objEnemyMelee", "sprEWalkBat", true},
    ActorArt{EnemySprite::Knife, "objEnemyMelee", "sprEWalkKnife", true},
    ActorArt{EnemySprite::Briefcase, "objESubwayStatic", "sprESubwayBriefcase", true},
    ActorArt{EnemySprite::Unarmed, "objEnemy", "sprEWalkUnarmed", true},
    ActorArt{EnemySprite::KnockedOut, "objKnockedOut", "sprEGetUp", false},
    ActorArt{EnemySprite::AttackClub, "objEnemyMelee", "sprEAttackClub", true},
    ActorArt{EnemySprite::AttackPipe, "objEnemyMelee", "sprEAttackPipe", true},
    ActorArt{EnemySprite::AttackBat, "objEnemyMelee", "sprEAttackBat", true},
    ActorArt{EnemySprite::AttackKnife, "objEnemyMelee", "sprEAttackKnife", true},
    ActorArt{EnemySprite::SearchClub, "objEnemyMelee", "sprESearchClub", false},
    ActorArt{EnemySprite::SearchPipe, "objEnemyMelee", "sprESearchPipe", false},
    ActorArt{EnemySprite::SearchBat, "objEnemyMelee", "sprESearchBat", false},
    ActorArt{EnemySprite::SearchKnife, "objEnemyMelee", "sprESearchKnife", false},
    ActorArt{EnemySprite::BackBlunt, "objDeadBody", "sprEBackBlunt", false},
    ActorArt{EnemySprite::FrontBlunt, "objDeadBody", "sprEFrontBlunt", false},
    ActorArt{EnemySprite::BackCut, "objDeadBody", "sprEBackCut", false},
    ActorArt{EnemySprite::BackBashed, "objDeadBody", "sprEBackBashed", false},
    ActorArt{EnemySprite::BluntKill, "objDeadBody", "sprEBluntKill", false},
    ActorArt{EnemySprite::FrontSlit, "objDeadBody", "sprEFrontSlit", false},
    ActorArt{EnemySprite::SubwayDead, "objDeadBody", "sprESubwayDead", false},
    ActorArt{EnemySprite::BackShotgun, "objDeadBody", "sprEBackShotgun", false},
    ActorArt{EnemySprite::FrontShotgun, "objDeadBody", "sprEFrontShotgun", false},
    ActorArt{EnemySprite::Crawl, "objECrawl", "sprECrawl", false},
    ActorArt{EnemySprite::BackThroat, "objDeadBody", "sprEBackThroat", false},
    ActorArt{EnemySprite::FrontSnap, "objDeadBody", "sprEFrontSnap", false},
    ActorArt{EnemySprite::BackCracked, "objDeadBody", "sprEBackCracked", false},
    ActorArt{EnemySprite::BackVomit, "objDeadBody", "sprEBackShotgunVomit", false},
    ActorArt{EnemySprite::BackJerk, "objDeadBody", "sprEBackHeadJerk", false},
    ActorArt{EnemySprite::BackHeadshot, "objDeadBody", "sprEBackHeadshot", false},
    ActorArt{EnemySprite::BackSnapped, "objDeadBody", "sprEBackShieldSnap", false},
    ActorArt{EnemySprite::Rifle, "objEnemy", "sprEWalkM16", true},
    ActorArt{EnemySprite::Shotgun, "objEnemy", "sprEWalkShotgun", true},
    ActorArt{EnemySprite::DoubleBarrel, "objEnemy", "sprEWalkDoubleBarrel", true},
    ActorArt{EnemySprite::GroundPierced, "objPPoolKill", "sprESwordKill", false},
    ActorArt{EnemySprite::DeadPierced, "objDeadBody", "sprEPoolKill", false},
    ActorArt{EnemySprite::Hewn, "objPAxeKill", "sprEAxeKill", false},
    ActorArt{EnemySprite::BackSlashed, "objDeadBody", "sprEBackSlashed", false},
    ActorArt{EnemySprite::GroundImpaled, "objPBrokenPoolKill", "sprEBrokenPoolKill", false},
    ActorArt{EnemySprite::BackImpaled, "objDeadBody", "sprEDeadBackPool", false},
    ActorArt{EnemySprite::FrontImpaled, "objDeadBody", "sprEDeadFrontPool", false},
    ActorArt{EnemySprite::GroundScalded, "objPBoilingPotKill", "sprEGroundBoiling", false},
    ActorArt{EnemySprite::DeadScalded, "objDeadBody", "sprEDeadBoiling", false},
    ActorArt{EnemySprite::Pistol, "objEnemy", "sprEWalkSilencer", true},
    ActorArt{EnemySprite::SearchPistol, "objEnemy", "sprESearchSilencer", false},
    ActorArt{EnemySprite::SearchRifle, "objEnemy", "sprESearchM16", false},
    ActorArt{EnemySprite::SearchShotgun, "objEnemy", "sprESearchShotgun", false},
    ActorArt{EnemySprite::SearchDoubleBarrel, "objEnemy", "sprESearchDoubleBarrel", false},
    ActorArt{EnemySprite::Sit, "objEnemySit", "sprEnemySit", false},
    ActorArt{EnemySprite::Rise, "objEnemySit", "sprEnemyRise", false},
    ActorArt{EnemySprite::BackRifle, "objDeadBody", "sprEBackMachinegun", false},
    ActorArt{EnemySprite::FrontRifle, "objDeadBody", "sprEFrontMachinegun", false},
    ActorArt{EnemySprite::Dog, "objDogPatrol", "sprDogWalk", false},
    ActorArt{EnemySprite::DogEat, "objDogBite", "sprDogEat", false},
    ActorArt{EnemySprite::Kneel, "objEHideM16", "sprEM16Crouching", false},
    ActorArt{EnemySprite::KneelAim, "objEHideM16", "sprEWalkM16", false},
    ActorArt{EnemySprite::Brute, "objEnemyFat", "sprEFatWalk", true},
    ActorArt{EnemySprite::BruteAttack, "objEnemyFat", "sprEFatAttack", true},
    ActorArt{EnemySprite::BruteSearch, "objEnemyFat", "sprESearchFat", false},
    ActorArt{EnemySprite::BruteDying, "objEnemyFat", "sprEFatDie", false},
    ActorArt{EnemySprite::BruteDead, "objDeadBody", "sprEFatDead", false},
    ActorArt{EnemySprite::Doorman, "objEnemyIdleGuard", "sprEStandGuard", false},
    ActorArt{EnemySprite::WaiterBottle, "objWaiter", "sprWaiterWalkWine", true},
    ActorArt{EnemySprite::WaiterTray, "objWaiter", "sprWaiterWalkFood", true},
    ActorArt{EnemySprite::WaiterGun, "objWaiter", "sprWaiterWalkUzi", true},
    ActorArt{EnemySprite::WaiterShotgun, "objDeadBody", "sprWaiterDeadShotgun", false},
    ActorArt{EnemySprite::WaiterRifle, "objDeadBody", "sprWaiterDeadMachinegun", false},
    ActorArt{EnemySprite::EatingGuest, "objFatmanEating", "sprFatmanEating", false},
    ActorArt{EnemySprite::EatingSurrender, "objFatmanEating", "sprFatmanEatingGiveUp", false},
    ActorArt{EnemySprite::EatingDead, "objFatmanEating", "sprFatmanEatingDie", false},
    ActorArt{EnemySprite::CallingGuest, "objFatmanTelephone", "sprFatmanTelephone", false},
    ActorArt{EnemySprite::CallingSurrender, "objFatmanTelephone", "sprFatmanTelephoneGiveUp", false},
    ActorArt{EnemySprite::CallingDead, "objFatmanTelephone", "sprFatmanTelephoneDie", false},
    ActorArt{EnemySprite::ToiletGuest, "objFatmanShit", "sprFatmanShit", false},
    ActorArt{EnemySprite::ToiletSurrender, "objFatmanShit", "sprFatmanShitGiveUp", false},
    ActorArt{EnemySprite::ToiletDead, "objFatmanShit", "sprFatmanShitDie", false},
    ActorArt{EnemySprite::ToiletBeheaded, "objFatmanShit", "sprFatmanShitDecapitated", false},
    ActorArt{EnemySprite::DogShot, "objDeadBody", "sprDogDeadShot", false},
    ActorArt{EnemySprite::DogBlunt, "objDeadBody", "sprDogDeadBlunt", false},
    ActorArt{EnemySprite::DogCut, "objDeadBody", "sprDogDeadCut", false},
    ActorArt{EnemySprite::Drinking, "objEnemySitDrink", "sprEDrinking", false},
    ActorArt{EnemySprite::Phoning, "objEnemyPhone", "sprEnemyCellPhone", false},
    ActorArt{EnemySprite::BackDrilled, "objDeadBody", "sprEBackDrill", false},
};

constexpr std::array hoboArt{
    ActorArt{EnemySprite::HoboBat, "objHobo", "sprHoboWalkBat", true},
    ActorArt{EnemySprite::HoboUnarmed, "objHobo", "sprHoboWalk", true},
    ActorArt{EnemySprite::HoboAttack, "objHobo", "sprHoboAttack", true},
    ActorArt{EnemySprite::HoboKnockedOut, "objHoboKnockedOut", "sprHoboGetUp", false},
    ActorArt{EnemySprite::HoboBashed, "objDeadBody", "sprHoboBashed", false},
    ActorArt{EnemySprite::HoboGround, "objDeadBody", "sprHoboGround", false},
};

constexpr std::array raidArt{
    ActorArt{EnemySprite::Officer, "objSwat", "sprSwatWalkM16", true},
    ActorArt{EnemySprite::OfficerDown, "objSwatKnockedOut", "sprSwatGetUp", false},
    ActorArt{EnemySprite::GiveUp, "objEGiveUp", "sprEGiveUp", false},
};

constexpr std::array stationArt{
    ActorArt{EnemySprite::PoliceRifle, "objPolice", "sprPoliceWalkM16", true},
    ActorArt{EnemySprite::PoliceShotgun, "objPolice", "sprPoliceWalkShotgun", true},
    ActorArt{EnemySprite::PoliceStick, "objPoliceMelee", "sprPoliceWalkNightStick", true},
    ActorArt{EnemySprite::PoliceUnarmed, "objPolice", "sprPoliceWalkUnarmed", true},
    ActorArt{EnemySprite::PoliceAttack, "objPoliceMelee", "sprPoliceAttackNightStick", true},
    ActorArt{EnemySprite::PoliceSearchRifle, "objPolice", "sprPoliceSearchM16", false},
    ActorArt{EnemySprite::PoliceSearchShotgun, "objPolice", "sprPoliceSearchShotgun", false},
    ActorArt{EnemySprite::PoliceSearchStick, "objPoliceMelee", "sprPoliceSearchNightStick", false},
    ActorArt{EnemySprite::PoliceDown, "objKnockedOut", "sprPoliceGetUp", false},
    ActorArt{EnemySprite::PoliceBackBlunt, "objDeadBody", "sprPoliceBackBlunt", false},
    ActorArt{EnemySprite::PoliceFrontBlunt, "objDeadBody", "sprPoliceFrontBlunt", false},
    ActorArt{EnemySprite::PoliceBackShotgun, "objDeadBody", "sprPoliceBackShotgun", false},
    ActorArt{EnemySprite::PoliceFrontShotgun, "objDeadBody", "sprPoliceFrontShotgun", false},
    ActorArt{EnemySprite::PoliceBackRifle, "objDeadBody", "sprPoliceBackMachinegun", false},
    ActorArt{EnemySprite::PoliceFrontRifle, "objDeadBody", "sprPoliceFrontMachinegun", false},
    ActorArt{EnemySprite::PoliceBluntKill, "objDeadBody", "sprPoliceBluntKill", false},
    ActorArt{EnemySprite::PoliceBashed, "objDeadBody", "sprPoliceBackBashed", false},
    ActorArt{EnemySprite::PoliceDrilled, "objDeadBody", "sprPoliceDeadDrill", false},
    ActorArt{EnemySprite::Inspector, "objInspector", "sprPInspectorWalk", true},
    ActorArt{EnemySprite::InspectorAttack, "objInspector", "sprPInspectorAttack", true},
    ActorArt{EnemySprite::InspectorSearch, "objInspector", "sprPInspectorSearch", false},
    ActorArt{EnemySprite::InspectorDying, "objInspector", "sprPInspectorDie", false},
    ActorArt{EnemySprite::InspectorDead, "objDeadBody", "sprPInspectorDead", false},
    ActorArt{EnemySprite::ChiefTalk, "objChief", "sprChiefTalk", false},
    ActorArt{EnemySprite::ChiefArm, "objChief", "sprChiefArm", false},
    ActorArt{EnemySprite::ChiefShoot, "objChief", "sprChiefShoot", false},
    ActorArt{EnemySprite::ChiefDying, "objChief", "sprChiefDie", false},
    ActorArt{EnemySprite::ChiefDead, "objDeadBody", "sprChiefDead", false},
};

// The people of the police station. All of them but the chief wear a uniform.
std::optional<EnemyKind> policeKind(std::string_view name) {
  if (name == "objPolice") return EnemyKind::Gunman;
  if (name == "objPolicePatrol") return EnemyKind::Guard;
  if (name == "objPoliceStationary") return EnemyKind::Sentry;
  if (name == "objPoliceMelee") return EnemyKind::Mobile;
  if (name == "objPoliceMeleeStationary") return EnemyKind::Stationary;
  if (name == "objInspector") return EnemyKind::Brute;
  if (name == "objChief") return EnemyKind::Chief;
  return std::nullopt;
}

std::optional<EnemyKind> enemyKind(std::string_view name, std::string_view sprite) {
  // Other sprites of objEnemy carry guns.
  if (name == "objEnemy") return sprite == "sprEWalkUnarmed" ? EnemyKind::Unarmed : EnemyKind::Gunman;
  if (name == "objEnemyPatrol") return EnemyKind::Guard;
  if (name == "objEnemyStationary") return EnemyKind::Sentry;
  if (name == "objEnemySit") return EnemyKind::Sitting;
  if (name == "objEnemyIdleGuard") return EnemyKind::Doorman;
  if (name == "objEnemyFat") return EnemyKind::Brute;
  if (name == "objWaiter") return EnemyKind::Waiter;
  if (name == "objFatmanEating") return EnemyKind::EatingGuest;
  if (name == "objFatmanTelephone") return EnemyKind::CallingGuest;
  if (name == "objFatmanShit") return EnemyKind::ToiletGuest;
  if (name == "objEnemyIdlePee") return EnemyKind::Pee;
  if (name == "objEnemyIdleSmoke") return EnemyKind::Smoke;
  if (name == "objEnemyMelee") return EnemyKind::Mobile;
  if (name == "objEnemyMeleeStationary") return EnemyKind::Stationary;
  if (name == "objEHideM16") return EnemyKind::Ambusher;
  if (name == "objDogPatrol") return EnemyKind::Dog;
  if (name == "objESubwayStatic") return EnemyKind::Briefcase;
  if (name == "objEnemySitDrink") return EnemyKind::Drinking;
  if (name == "objEnemyPhone") return EnemyKind::Phoning;
  return std::nullopt;
}

// These couches and desks go around a corner, and people stand between their parts. Their square mask would cover that place.
std::span<const CollisionBox> cornerCouch(std::string_view name) {
  static constexpr std::array office{CollisionBox{-32, -32, -8, 32}, CollisionBox{-8, 8, 32, 32}};
  static constexpr std::array black{CollisionBox{-32, -32, 32, -13}, CollisionBox{-32, -32, -13, 32}};
  static constexpr std::array pink{CollisionBox{-32, -32, 32, -13}, CollisionBox{13, -32, 32, 32}};
  // The way behind the bar is between a post and the counter.
  static constexpr std::array bar{CollisionBox{-89, -3, -84, 13}, CollisionBox{-54, -13, 128, 13}};
  static constexpr std::array suite{CollisionBox{-26, -40, -2, 41}, CollisionBox{-2, 19, 25, 41}};
  // The machine, the pile and the boxes of the janitors stand along two walls, and their manhole lies between them.
  static constexpr std::array equipment{CollisionBox{0, 32, 6, 48}, CollisionBox{0, 48, 36, 96}, CollisionBox{0, 96, 30, 120}, CollisionBox{0, 120, 69, 140},
                                        CollisionBox{69, 132, 120, 140}, CollisionBox{99, 124, 114, 132}, CollisionBox{90, 20, 105, 28}};
  // The front desk is a ring with two gates, and the other one is open at its lower side.
  static constexpr std::array frontDesk{CollisionBox{-96, -48, 96, -30}, CollisionBox{-96, -30, -79, -17}, CollisionBox{79, -30, 96, -17},
                                        CollisionBox{-96, 11, -79, 31}, CollisionBox{79, 11, 96, 31}, CollisionBox{-96, 31, 96, 48}};
  static constexpr std::array entryDesk{CollisionBox{-63, -16, 62, 1}, CollisionBox{-63, 1, -46, 21}, CollisionBox{45, 1, 62, 21}};
  if (name == "objPoliceFrontDesk") return frontDesk;
  if (name == "objPoliceEntryDesk") return entryDesk;
  if (name == "objAndersCouch" || name == "objOldCouch") return office;
  if (name == "objHotelSuiteSofa") return suite;
  if (name == "objShittyBar") return bar;
  if (name == "objManholeEquipment") return equipment;
  if (name == "objKaraokeCouchBlack") return black;
  if (name == "objKaraokeCouchPink") return pink;
  return {};
}

std::optional<HomeNote> paperNote(std::string_view name) {
  if (name == "objPlayerForm" || name == "objMCForm") return HomeNote::Newsletter;
  if (name == "objKitchenCounterClip3") return HomeNote::SixBodies;
  if (name == "objLivingRoomClip1") return HomeNote::Monster;
  if (name == "objKitchenCounterClip1") return HomeNote::Massacre;
  if (name == "objLivingRoomClip2") return HomeNote::Producer;
  if (name == "objKitchenCounterClip2") return HomeNote::Bomb;
  if (name == "objKitchenShelfClip") return HomeNote::MaskMurders;
  if (name == "objBedClip") return HomeNote::ShootOut;
  if (name == "objInvestigationFileSpread") return HomeNote::PoliceFiles;
  return std::nullopt;
}

// Every transition widens sprMask by 0.25 per iteration across its direction, until its probe one pixel
// further hits a solid.
CollisionBox stairTrigger(const Stairway& stairs, std::span<const CollisionBox> obstacles) {
  const bool wide = stairs.direction.x == 0;
  const auto position = stairs.arrow.position;
  const auto probe = position + (wide ? glm::vec2(1, 0) : glm::vec2(0, 1));
  f32 stretch = 1;
  const auto widened = [&](glm::vec2 place) {
    return enclosingBox(collisionShape(stairs.trigger, place, 0, wide ? glm::vec2(stretch, 1) : glm::vec2(1, stretch)));
  };
  auto bounds = widened(probe);
  const auto overlapsProbe = [&](const CollisionBox& box) {
    return bounds.left < box.right && bounds.right > box.left &&
           bounds.top < box.bottom && bounds.bottom > box.top;
  };
  const bool hasWall = std::ranges::any_of(obstacles, [&](auto box) {
    return wide ? box.left >= probe.x && box.top < bounds.bottom && box.bottom > bounds.top :
                  box.top >= probe.y && box.left < bounds.right && box.right > bounds.left;
  });
  while (hasWall && std::ranges::none_of(obstacles, overlapsProbe)) {
    stretch += 0.25F;
    bounds = widened(probe);
  }
  return widened(position);
}

// The bounds of the opaque pixels in a sprite frame.
CollisionBox opaqueBounds(const AtlasIndex& atlas, const SpriteDraw& frame) {
  // The atlas leaves out the transparent edges.
  const auto& image = atlas.image(frame.texture);
  const auto corner = glm::vec2(image.offset) - frame.origin;
  return {corner.x, corner.y, corner.x + static_cast<f32>(image.place.width), corner.y + static_cast<f32>(image.place.height)};
}

// Takes the gameplay instances out of the scenery and loads the art that they need.
class WalkRoomBuilder {
public:
  WalkRoomBuilder(WalkRoom& room, const std::filesystem::path& path, PixelRect bounds, Resources& resources)
      : room_(room), directory_(path.parent_path()), bounds_(bounds), resources_(resources) {}

  bool place(RoomInstance& instance);
  void placeRailPosts(const roomdata::Room& room);
  void loadArt();

private:
  bool placeTransition(RoomInstance& instance);
  bool placePlayer(const RoomInstance& instance);
  bool placeEnemy(const RoomInstance& instance);
  bool placeSubway(RoomInstance& instance);
  bool placeAlley(const RoomInstance& instance);
  bool placeVilla(const RoomInstance& instance);
  bool placeBomb(const RoomInstance& instance);
  bool placeSewer(const RoomInstance& instance);
  bool placeHotel(const RoomInstance& instance);
  bool placeNeighbors(const RoomInstance& instance);
  bool placeClub(const RoomInstance& instance);
  bool placeRaid(const RoomInstance& instance);
  bool placeSauna(const RoomInstance& instance);
  bool placeVan(const RoomInstance& instance);
  bool placeHomecoming(const RoomInstance& instance);
  bool placeHospital(RoomInstance& instance);
  HospitalArt& hospital();
  bool placeClubOwner(const RoomInstance& instance);
  bool placeStation(const RoomInstance& instance);
  bool placeWardrobe(const RoomInstance& instance);
  bool placeMansion(const RoomInstance& instance);
  bool placeHall(const RoomInstance& instance);
  bool placeOldMan(const RoomInstance& instance);
  bool placeRider(const RoomInstance& instance);
  bool placePhoneRaid(const RoomInstance& instance);
  bool placeJanitors(const RoomInstance& instance);
  void placeRiderPhone(const RoomInstance& instance);
  bool placeCar(const RoomInstance& instance);
  bool placeSolid(RoomInstance& instance);
  bool placeStory(const RoomInstance& instance);
  void placeHome(const RoomInstance& instance);
  void placeShop(const RoomInstance& instance);
  void placeThreat(const RoomInstance& instance);
  void placeDelusion(const RoomInstance& instance);
  bool placeWeapon(const RoomInstance& instance);
  bool placeGlass(const RoomInstance& instance);
  bool placeDecoration(const RoomInstance& instance);

  void closeHouse();
  void loadActors(std::span<const ActorArt> actors);
  void loadBriefcaseArt();
  void loadPlayerArt();
  void loadRiderArt();
  void loadEffectArt();
  void loadHudArt();

  CollisionBox maskBounds(const RoomInstance& instance) {
    return placedMask(resources_.sprite(instance.mask).mask, instance.draw);
  }

  WalkRoom& room_;
  std::filesystem::path directory_;
  PixelRect bounds_;
  Resources& resources_;
  std::vector<CollisionBox> rails_;
  // The office of the executive, until he is there himself.
  std::vector<SpriteDraw> golfBag_;
  std::pair<glm::vec2, CollisionBox> desk_;
  // The floor of glass looks the same on every visit.
  std::mt19937 sparkle_;
};

bool WalkRoomBuilder::place(RoomInstance& instance) {
  return placeTransition(instance) || placePlayer(instance) || placeEnemy(instance) || placeSubway(instance) ||
         placeAlley(instance) || placeVilla(instance) || placeBomb(instance) || placeSewer(instance) || placeHotel(instance) || placePhoneRaid(instance) || placeNeighbors(instance) || placeClub(instance) || placeRaid(instance) || placeSauna(instance) || placeVan(instance) || placeHomecoming(instance) || placeHospital(instance) || placeClubOwner(instance) || placeStation(instance) || placeWardrobe(instance) || placeMansion(instance) || placeRider(instance) || placeCar(instance) || placeStory(instance) || placeWeapon(instance) ||
         placeGlass(instance) || placeSolid(instance) || placeDecoration(instance);
}

bool WalkRoomBuilder::placeTransition(RoomInstance& instance) {
  if (instance.name == "objBackgroundColor") room_.gradient = true;
  if (instance.name == "objBackgroundColorClear") room_.gradient = room_.brightGradient = true;
  if (instance.name != "objTransitioner" && instance.name != "objTeleporter") return false;
  const auto* stairs = instance.placement.stair_direction();
  // Stairs of a room without gameplay rules lead nowhere.
  if (!stairs) return true;
  const glm::vec2 direction{stairs->x(), stairs->y()};
  auto destination = destinationPath(directory_, instance.placement);
  if (std::abs(direction.x) + std::abs(direction.y) != 1 || destination.empty()) {
    throw RuntimeError("Invalid stair direction or destination");
  }
  const auto arrival = instance.draw.position - direction * 22.0F;
  const auto* shift = instance.placement.stair_shift();
  // The frames of the arrow point right, up, left and down.
  resources_.setSprite(instance.draw, "sprGoArrow", direction.x > 0 ? 0 : direction.y < 0 ? 1 : direction.x < 0 ? 2 : 3);
  auto& stairway = room_.stairs.emplace_back(std::move(destination), arrival, direction, resources_.sprite(instance.mask).mask,
                                             shift ? glm::vec2(shift->x(), shift->y()) : glm::vec2(0), instance.draw, resources_.animation("sprArrowGray", instance.draw.depth));
  for (auto& frame : stairway.usedArrow) {
    frame.position = instance.draw.position;
    frame.rotation = direction.x != 0 ? direction.x * 90 : direction.y > 0 ? 0 : 180;
  }
  return true;
}

bool WalkRoomBuilder::placePlayer(const RoomInstance& instance) {
  if (instance.name == "objPlayerHospital" || instance.name == "objHospitalTalk") {
    // The camera stands where nobody plays.
    const auto& patient = resources_.object("objPlayerHospital");
    room_.spawn = instance.draw.position;
    room_.body = resources_.animation(patient.sprite, patient.depth);
    room_.playerMask = resources_.sprite(patient.mask).mask;
    return true;
  }
  if (instance.name != "objPlayerMouse" && instance.name != "objPlayerMouseHouse") return false;
  room_.spawn = instance.draw.position;
  room_.spawnInventory.briefcase = instance.sprite == "sprPWalkBag";
  const bool gown = instance.sprite == "sprPWalkHospital";
  room_.body = resources_.animation(room_.spawnInventory.briefcase || gown ? std::string_view(instance.object.sprite) : instance.sprite,
                                    instance.draw.depth);
  room_.playerMask = resources_.sprite(instance.mask).mask;
  return true;
}

bool WalkRoomBuilder::placeEnemy(const RoomInstance& instance) {
  const auto police = policeKind(instance.name);
  const auto kind = police ? police : enemyKind(instance.name, instance.sprite);
  if (!kind || !instance.visible) return false;
  // The source turns the men at the suite in its room, but draws them in a random direction.
  const auto direction = *kind == EnemyKind::Doorman ? flatbuffers::Optional<f32>(instance.draw.rotation) : instance.placement.direction();
  room_.enemies.push_back({*kind, instance.draw.position, direction,
                           // The idle men of the Metro have no guns.
                           room_.id == RoomId::StationEntrance && (*kind == EnemyKind::Pee || *kind == EnemyKind::Smoke) ? WeaponKind::None :
                           instance.sprite == "sprEWalkSilencer" ? WeaponKind::Pistol :
                           instance.sprite == "sprEWalkDoubleBarrel" ? WeaponKind::DoubleBarrel :
                           instance.sprite == "sprEWalkShotgun" || instance.sprite == "sprPoliceWalkShotgun" ? WeaponKind::Shotgun : WeaponKind::Rifle, instance.sprite == "sprWaiterWalkFood",
                           police && *police != EnemyKind::Chief});
  return true;
}

bool WalkRoomBuilder::placeSubway(RoomInstance& instance) {
  if (room_.id != RoomId::StationEntrance) return false;
  auto& draw = instance.draw;
  if (instance.name == "objTrain") {
    if (draw.position.x >= static_cast<f32>(bounds_.width) * 0.5F) {
      // The right train remains hidden. GMX leaves its body solid.
      room_.obstacles.push_back(maskBounds(instance));
      return true;
    }
    // The left train is hidden on first entry and needs a separate collision state during the wave.
    resources_.setSprite(draw, instance.sprite, 0);
    if (!room_.train) room_.train.emplace();
    room_.train->draw = draw;
    room_.train->bounds = maskBounds(instance);
    return true;
  }
  if (instance.name == "objSubwayDoor") {
    if (!room_.train) room_.train.emplace();
    auto& train = *room_.train;
    train.doors.push_back({draw.position, instance.placement.train_door_opens()});
    if (train.frames.empty()) train.frames = resources_.animation(instance.sprite, draw.depth);
    return true;
  }
  return false;
}

bool WalkRoomBuilder::placeAlley(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  const bool sideways = instance.name == "objVertBarrier";
  if ((sideways || instance.name == "objHorBarrier") && instance.placement.exit_barrier()) {
    room_.exitBarriers.push_back({maskBounds(instance), instance.placement.exit_barrier(), sideways});
    return true;
  }
  if (instance.name != "objDumpster") return false;
  auto frames = resources_.animation(instance.sprite, draw.depth);
  for (auto& frame : frames) frame.position = draw.position;
  const auto bounds = maskBounds(instance);
  auto arrow = resources_.animation("sprArrow", draw.depth).front();
  arrow.position = draw.position + glm::vec2(32, 60);
  arrow.rotation = 180;
  auto deposit = resources_.animation("sprPLeaveBag", resources_.object("objPlayerMouse").depth);
  if (frames.size() != 4 || deposit.size() != 6) throw RuntimeError("Missing GMX dumpster or deposit frames");
  room_.dumpster = Dumpster{std::move(frames), bounds, std::move(arrow), std::move(deposit),
                            resources_.animation("sprPVomit", resources_.object("objPVomit").depth)};
  room_.obstacles.push_back(bounds);
  return true;
}

bool WalkRoomBuilder::placeVilla(const RoomInstance& instance) {
  if (instance.name != "objGate" && instance.name != "objBoss1Spawn" && instance.name != "objGirlfriend") return false;
  if (!room_.producer) room_.producer.emplace();
  auto& art = *room_.producer;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 frame, i32 depth, glm::vec2 offset = {0, 0}) {
    auto pose = resources_.animation(sprite, depth).at(static_cast<usize>(frame));
    pose.position = draw.position + offset;
    return pose;
  };
  if (instance.name == "objGate") {
    art.gate = placed("sprGate", 0, draw.depth);
    art.openGate = placed("sprGate", 1, draw.depth);
    art.gateBounds = maskBounds(instance);
    room_.obstacles.push_back(art.gateBounds);
    return true;
  }
  if (instance.name == "objGirlfriend") {
    art.girl.push_back(placed("sprGirlfriendDrugged", 0, draw.depth));
    for (i32 frame = 0; frame < 2; ++frame) art.girl.push_back(placed("sprGirlfriendTalk", frame, draw.depth));
    art.girlBounds = maskBounds(instance);
    art.arrow = resources_.animation("sprArrow", draw.depth).front();
    return true;
  }
  art.idle = placed("sprBoss1Idle", 0, draw.depth);
  art.chair = placed("sprBoss1Chair", 0, resources_.object("objBossChair").depth);
  art.chairBounds = placedMask(resources_.sprite("sprBoss1Chair").mask, art.chair);
  // The chair appears later, but it is furniture then.
  room_.furniture.push_back(art.chairBounds);
  room_.lowObstacles.push_back(art.chairBounds);
  // objBoss1Spawn throws the jacket beside the chair.
  art.jacket = placed("sprBossJacket", 0, resources_.object("objBossJacket").depth, {-24, 0});
  art.jacket.rotation = 180;
  const auto depth = resources_.object("objBoss1").depth;
  const auto fallen = resources_.object("objBoss1Down").depth;
  art.mask = resources_.sprite(resources_.object("objBoss1").mask).mask;
  art.walk = resources_.animation("sprBoss1Walk", depth);
  art.legs = resources_.animation("sprEFatLegs", depth);
  art.attack = resources_.animation("sprBoss1Attack", depth);
  art.taunt = resources_.animation("sprBoss1Taunt", depth);
  art.shot = resources_.animation("sprBoss1Shot", fallen);
  art.rise = resources_.animation("sprBoss1GetUp", fallen);
  art.beg = resources_.animation("sprBoss1Beg", fallen);
  art.finish = resources_.animation("sprBoss1Finish", resources_.object("objBoss1Die").depth);
  art.corpse = resources_.animation("sprBoss1Dead", resources_.object("objDeadBody").depth).front();
  art.carry = resources_.animation("sprPWalkGirlfriend", resources_.object("objPlayerMouse").depth);
  return true;
}

bool WalkRoomBuilder::placeBomb(const RoomInstance& instance) {
  // objExplosion breaks the window at this place.
  const bool window = room_.id == RoomId::BombHouseFloor && instance.name == "objWindowV" && instance.draw.position == glm::vec2(64, 224);
  const bool tinker = instance.name == "objEBombTinker";
  const bool guard = instance.name == "objEStandGuardBomb";
  const bool carrier = instance.name == "objBombGuy";
  const bool cables = instance.name == "objBombCables";
  const bool explosion = instance.name == "objExplosion";
  if (!window && !tinker && !guard && !carrier && !cables && !explosion) return false;
  if (!room_.bomb) room_.bomb.emplace();
  auto& art = *room_.bomb;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth, f32 angle = 0) {
    auto frames = resources_.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = angle;
    }
    return frames;
  };
  if (explosion) {
    art.position = draw.position;
    art.flames = placed("sprRoomExplosion", draw.depth);
    art.smoke = placed("sprExplosionSmoke", draw.depth);
    const auto& leaf = resources_.object("objDestroyedDoor");
    art.leaf = resources_.animation(leaf.sprite, leaf.depth);
  } else if (window) {
    art.window = placed(instance.sprite, draw.depth).front();
    art.brokenWindow = placed("sprWindowExplode", resources_.object("objWindowExplode").depth);
    room_.obstacles.push_back(maskBounds(instance));
  } else if (carrier) {
    art.carrier = placed(instance.sprite, draw.depth);
    art.remains = placed("sprBombGuyDie", resources_.object("objBombGuyDie").depth);
    art.crater = placed("sprBombGround", resources_.object("objBombGround").depth).front();
    room_.furniture.push_back(maskBounds(instance));
  } else if (cables) {
    art.cables = placed(instance.sprite, draw.depth).front();
    art.brokenCables = placed("sprBombCablesBroken", draw.depth);
  } else if (tinker) {
    art.tinker = placed(instance.sprite, draw.depth, -45);
    art.tinkerBody = placed("sprExplodedBody2", draw.depth, 45).front();
    art.tinkerMask = resources_.sprite("sprExplodedBody2").mask;
  } else {
    art.guard = placed(instance.sprite, draw.depth, draw.rotation).front();
    art.guardBody = placed("sprExplodedBody1", draw.depth, -90).front();
    art.guardMask = resources_.sprite("sprExplodedBody1").mask;
  }
  return true;
}

bool WalkRoomBuilder::placeSewer(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  const auto playerDepth = resources_.object("objPlayerMouse").depth;
  if (instance.name == "objSecretSewer") {
    auto touch = maskBounds(instance);
    touch.left += 6;
    touch.right += 6;
    const auto grateDepth = resources_.object("objSewerGrate").depth;
    Hatch hatch{.down = true, .position = draw.position, .touch = touch, .destination = destinationPath(directory_, instance.placement),
                // The Room Start event of objSecretSewer puts the player here.
                .arrival = {580, 528}, .climb = resources_.animation("sprPlayerClimbDown", playerDepth),
                .grate = resources_.animation("sprSecretSewerGrate", grateDepth).front(), .open = resources_.animation("sprPOpenSewer", playerDepth),
                .arrow = resources_.animation("sprArrow", grateDepth).front()};
    hatch.grate.position = draw.position;
    room_.hatch = std::move(hatch);
    return false;
  }
  if (instance.name == "objLadder") {
    auto touch = maskBounds(instance);
    touch.left -= 8;
    touch.right -= 8;
    room_.hatch = Hatch{.down = false, .position = draw.position, .touch = touch, .destination = destinationPath(directory_, instance.placement),
                        .climb = resources_.animation(withBiker(room_.id) ? "sprMCClimbUp" : "sprPlayerClimbUp", playerDepth)};
    return false;
  }
  if (instance.name == "objCrocodileMan") {
    Crocodile art{resources_.animation(instance.sprite, draw.depth), resources_.animation("sprCrocodileManDie", draw.depth)};
    for (auto* frames : {&art.talk, &art.die}) {
      for (auto& frame : *frames) frame.position = draw.position;
    }
    room_.crocodile = std::move(art);
    const auto bounds = maskBounds(instance);
    room_.obstacles.push_back(bounds);
    room_.lowObstacles.push_back(bounds);
    return true;
  }
  if (instance.name != "objSecretMask") return false;
  HiddenMask find{static_cast<i32>(instance.frame), std::nullopt, draw, {}};
  resources_.setSprite(find.head, instance.sprite, static_cast<i32>(instance.frame));
  find.head.rotation = 20;
  find.bounds = placedMask(resources_.sprite(instance.sprite).mask, find.head);
  room_.hiddenMasks.push_back(std::move(find));
  return true;
}

bool WalkRoomBuilder::placeHotel(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth) {
    auto frames = resources_.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
    }
    return frames;
  };
  if (instance.name == "objElevator" || instance.name == "objHospitalElevator") {
    const auto* shift = instance.placement.stair_shift();
    auto destination = destinationPath(directory_, instance.placement);
    // The last elevators of the hospital and of the game only let the player out.
    if (!shift && !destination.empty()) throw RuntimeError("An elevator needs a shift");
    const auto part = [&](CollisionBox box) { return placedMask(box, draw); };
    Elevator elevator{.floor = placed("sprElevatorFloor", draw.depth).front(), .cabin = placed(instance.sprite, draw.depth),
                      .inside = part(resources_.sprite("sprElevatorFloor").mask), .gate = part({-32, -32, 40, -26}),
                      .destination = std::move(destination), .shift = shift ? glm::vec2(shift->x(), shift->y()) : glm::vec2(0),
                      .arrow = resources_.animation("sprArrow", draw.depth).front()};
    elevator.arrow.position = draw.position;
    elevator.arrow.rotation = draw.rotation;
    // sprElevator has a thin wall around the floor, with the door in the middle of its upper side.
    for (const auto& wall : {part({-40, -32, -32, 40}), part({40, -32, 48, 40}), part({-40, 33, 48, 40}), elevator.gate}) room_.obstacles.push_back(wall);
    room_.elevators.push_back(std::move(elevator));
    return true;
  }
  if (instance.name == "objJanitorClean" || instance.name == "objJanitorVacuum") {
    room_.janitor = Janitor{draw.position, instance.name == "objJanitorClean" ? Face::Dennis : Face::Jonatan};
    return false;
  }
  if (instance.name == "objFireAxe") {
    auto touch = maskBounds(instance);
    touch.left += 4;
    touch.right += 4;
    room_.axeCase = AxeCase{placed(instance.sprite, draw.depth), touch, draw.position - glm::vec2(4, 0)};
    return true;
  }
  if (instance.name == "objPoolChair") {
    // The room places the pool first. Half of the chair has to fit in at each side.
    const auto holds = [&](const CollisionBox& box) {
      return draw.position.x > box.left && draw.position.x < box.right && draw.position.y > box.top && draw.position.y < box.bottom;
    };
    const auto pool = std::ranges::find_if(room_.obstacles, holds);
    if (pool == room_.obstacles.end()) throw RuntimeError("A chair floats without a pool");
    auto chair = placed(instance.sprite, draw.depth).front();
    chair.rotation = 20;
    const Decoration::Drift drift{0.05F * directionVector(130), {pool->left + 24, pool->top + 24, pool->right - 23, pool->bottom - 23}};
    room_.decorations.push_back({.frames = {std::move(chair)}, .firstFrame = 0, .frameSpeed = 0, .drift = drift});
    return true;
  }
  if (room_.id != RoomId::HotelSuite || instance.name != "objWindowV" || draw.position != glm::vec2(480, 256)) return false;
  const auto playerDepth = resources_.object("objPWalkWindow").depth;
  auto touch = maskBounds(instance);
  room_.obstacles.push_back(touch);
  touch.left -= 16;
  touch.right -= 16;
  Ledge ledge{.touch = touch, .window = placed(instance.sprite, draw.depth).front(), .shadow = instance.shadow, .sill = placed("sprWindowSill", draw.depth).at(1),
              .casement = placed("sprWindowOpen", resources_.object("objWindowOpen").depth), .arrow = resources_.animation("sprArrow", draw.depth).front(),
              .start = draw.position + glm::vec2(-6, 16), .climbOut = resources_.animation("sprPClimbWindow", playerDepth),
              .walk = resources_.animation("sprPWalkLedge", playerDepth), .climbOver = resources_.animation("sprPClimbLedge", playerDepth)};
  for (auto& frame : ledge.casement) {
    frame.position.x += 6;
    frame.scale.x = -1;
  }
  ledge.arrow.position = draw.position + glm::vec2(-12, 16);
  ledge.arrow.rotation = 90;
  room_.ledge = std::move(ledge);
  return true;
}

bool WalkRoomBuilder::placeNeighbors(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  const auto signs = resources_.object("objEffectorHouse").depth;
  const auto placed = [&](std::string_view sprite, f32 rotation) {
    auto frames = resources_.animation(sprite, draw.depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = rotation;
    }
    return frames;
  };
  const auto arrow = [&] {
    auto sign = resources_.animation("sprArrow", signs).front();
    sign.position = draw.position;
    return sign;
  };
  if (instance.name == "objPhone") {
    room_.telephone = Telephone{placed(instance.sprite, 0), maskBounds(instance), arrow(), resources_.animation("sprPTakePhone", resources_.object("objPlayerMouse").depth)};
    return true;
  }
  if (instance.name == "objGolfBag") {
    auto frames = placed(instance.sprite, 20);
    const auto bounds = enclosingBox(collisionShape(resources_.sprite(instance.sprite).mask, draw.position, 20));
    room_.golfBag = GolfBag{std::move(frames), bounds, arrow()};
    return true;
  }
  if (instance.name != "objBoss2") return false;
  const auto art = [&](std::string_view sprite, std::string_view object) { return resources_.animation(sprite, resources_.object(object).depth); };
  room_.biker = BikerArt{.position = draw.position, .computer = art("sprBoss2Computer", "objBoss2"), .legs = art("sprBikerLegs", "objBoss2"),
                         .walk = art("sprBoss2Walk", "objBoss2"), .draw = art("sprBoss2WalkCleaver", "objBoss2"), .swing = art("sprBoss2AttackCleaver", "objBoss2"),
                         .toss = art("sprBoss2Throw", "objBoss2"), .dodge = art("sprBoss2Dodge", "objBoss2"), .pry = art("sprBoss2Pry", "objBoss2Pry"),
                         .rise = art("sprBoss2GetUp2", "objBoss2GetUp"), .fall = art("sprBoss2CrawlStart", "objBoss2Crawl"), .crawl = art("sprBoss2Crawl", "objBoss2Crawl"),
                         .finish = art("sprPClubBoss2", "objPClubBoss2"), .clubbed = art("sprBoss2Clubbed", "objPClubBoss2"), .cleaver = art("sprCleaver", "objCleaver").front(),
                         .pryMask = resources_.sprite("sprBoss2Pry").mask, .pryRoom = resources_.sprite("sprBoss2PryMask").mask, .arrow = arrow()};
  return true;
}

bool WalkRoomBuilder::placeClub(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  const bool tile = instance.name == "objDanceFloor";
  const bool lamp = instance.name == "objDiscoLight";
  const bool spotlight = instance.name == "objSpotlight";
  if (!tile && !lamp && !spotlight && instance.name != "objDiscoLights") return false;
  if (!room_.danceFloor) room_.danceFloor.emplace();
  auto& floor = *room_.danceFloor;
  const auto placed = [&] {
    auto picture = resources_.animation(instance.sprite, draw.depth).front();
    picture.position = draw.position;
    return picture;
  };
  if (lamp) floor.lamps.push_back(placed());
  if (spotlight) {
    const auto* area = instance.placement.area();
    if (!area) throw RuntimeError("A spotlight needs an area");
    floor.spotlights.push_back({placed(), {static_cast<f32>(area->x()), static_cast<f32>(area->y()), static_cast<f32>(area->x() + area->width()),
                                           static_cast<f32>(area->y() + area->height())}});
  }
  if (!tile) return true;
  if (floor.tiles.empty()) {
    floor.patterns = resources_.animation(instance.sprite, draw.depth);
    floor.frame = resources_.animation("sprDanceFloorFrame", draw.depth);
    for (usize index = 0; index < floor.glow.size(); ++index) floor.glow[index] = resources_.animation(fmt::format("sprDanceFloorLight{}", index), draw.depth);
  }
  // Each tile starts at its own step. Five is prime to the eight steps of the pulse, so a tile never starts with the next one.
  floor.tiles.push_back({draw.position, static_cast<i32>(floor.tiles.size() * 5 % 8)});
  return true;
}

bool WalkRoomBuilder::placeRaid(const RoomInstance& instance) {
  if (!inDen(room_.id)) return false;
  const auto& draw = instance.draw;
  if (instance.name == "objSwatFade") {
    // It hides the stairs of the police in black. A trace of them shines through and flickers.
    std::vector<SpriteDraw> frames;
    for (const auto red : {0.02F, 0.09F, 0.05F, 0.0F, 0.07F, 0.03F, 0.1F}) {
      auto& frame = frames.emplace_back(draw);
      resources_.setSprite(frame, instance.sprite, 0);
      frame.color = gm::pack(glm::mix(gm::white, gm::red, red));
      frame.subtract = true;
    }
    room_.decorations.push_back({std::move(frames), 0, 1, std::nullopt});
    return true;
  }
  if (!room_.raid) room_.raid.emplace();
  auto& raid = *room_.raid;
  const auto placed = [&](std::string_view sprite) {
    auto pose = draw;
    resources_.setSprite(pose, sprite, 0);
    return pose;
  };
  if (instance.name == "objSwatOpenDoor") {
    raid.leader = draw.position;
    raid.sign = resources_.animation("sprSwatSign", draw.depth);
    raid.kick = resources_.animation("sprSwatKickDoor", draw.depth);
  } else if (instance.name == "objSwatSpawn") {
    raid.crew = draw.position;
  } else if (instance.name == "objLaser") {
    raid.sniper = draw.position;
  } else if (instance.name == "objSwatVan" || instance.name == "objCopCar") {
    const auto bounds = maskBounds(instance);
    raid.vehicles.push_back({placed(instance.sprite), bounds, instance.name == "objCopCar"});
    room_.lowObstacles.push_back(bounds);
  } else if (room_.id == RoomId::DenFloor && instance.name == "objWindowH") {
    raid.windows.push_back({placed(instance.sprite), placed("sprBrokenWindow"), maskBounds(instance)});
    room_.obstacles.push_back(raid.windows.back().bounds);
  } else {
    return false;
  }
  return true;
}

bool WalkRoomBuilder::placeSauna(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  if (instance.name == "objSaunaSteam") {
    auto clouds = resources_.animation(instance.sprite, draw.depth);
    for (auto& cloud : clouds) {
      cloud.position = draw.position;
      cloud.additive = true;
    }
    room_.steam = Steam{std::move(clouds)};
    return true;
  }
  // These two are not solid at first, but scrLook makes all furniture solid as soon as somebody looks for the player.
  if (instance.name == "objSaunaCurtain" || instance.name == "objEnormousFountain") {
    room_.obstacles.push_back(maskBounds(instance));
    room_.lowObstacles.push_back(maskBounds(instance));
  }
  return false;
}

bool WalkRoomBuilder::placeVan(const RoomInstance& instance) {
  if (instance.name != "objBoss3Spawn") return false;
  const auto art = [&](std::string_view sprite, std::string_view object) { return resources_.animation(sprite, resources_.object(object).depth); };
  const auto mask = [&](std::string_view sprite) { return resources_.sprite(sprite).mask; };
  VanArt van{.body = mask("sprVanTop"), .drive = art("sprVan", "objVan"), .open = art("sprVanOpenDoor", "objVan"), .top = art("sprVanTop", "objVan").front(),
             .crew = art("sprVanDoorsOpen", "objVan"), .floor = art("sprVanBottom", "objVanBottom").front(), .door = art("sprVanDoor", "objVan").front(),
             .head = art("sprBoss3Head", "objVan").front(), .bottle = art("sprMolotov", "objMolotov"), .bottleMask = mask("sprMolotov"),
             .burst = art("sprBottleExplode", "objBottleExplosion"), .spray = art("sprBottleExplodeFlame", "objBottleExplosion"),
             .flames = art("sprBottleFlames", "objBottleExplosion"), .reach = {}, .burningWalk = art("sprBurningWalk", "objBurningGuy"),
             .burningLegs = art("sprBurningLegs", "objBurningGuy"), .burnt = art("sprBurningDie", "objDeadBurning"),
             .leaf = art("sprDestroyedDoor", "objOfficeDoor"), .leafMasks = {}, .pillars = {},
             .walk = art("sprBoss3Walk", "objBoss3"), .legs = art("sprBoss3Legs", "objBoss3"), .kneel = art("sprBoss3GiveUp", "objBoss3Kneel"),
             .kneelMask = mask("sprBoss3GiveUp"), .beating = art("sprBoss3Bash", "objBoss3Dead"), .breaking = art("sprBoss3BreakArm", "objBoss3Dead"),
             .corpse = art("sprBoss3Dead", "objBoss3Dead").front(), .burning = art("sprBoss3Burning", "objBoss3Dead"),
             .ash = art("sprBoss3Ash", "objBoss3Dead").front(), .lighter = art("sprPlayerLighter", "objBoss3Dead")};
  room_.noise = resources_.animation("sprNoise", 0);
  const auto& atlas = AtlasIndex::of(directory_.parent_path());
  for (const auto& frame : van.burst) {
    const auto bounds = opaqueBounds(atlas, frame);
    van.reach.push_back(std::min(bounds.right - bounds.left, bounds.bottom - bounds.top) * 0.5F);
  }
  for (const auto& frame : van.leaf) van.leafMasks.push_back(opaqueBounds(atlas, frame));
  room_.van = std::move(van);
  return true;
}

bool WalkRoomBuilder::placeHomecoming(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  if (room_.id == RoomId::Homecoming && (instance.name == "objGirlfriendDead" || instance.name == "objAssassinSitUzi")) {
    if (!room_.murderer) room_.murderer.emplace();
    auto& murderer = *room_.murderer;
    if (instance.name == "objGirlfriendDead") {
      murderer.girl = draw.position;
      return false;
    }
    const auto picture = [&](std::string_view sprite) { return resources_.animation(sprite, draw.depth).front(); };
    murderer.position = draw.position;
    murderer.mask = resources_.sprite(instance.mask).mask;
    murderer.sitting = picture(instance.sprite);
    murderer.legs = picture("sprAssassinSitLegs");
    murderer.aiming = picture("sprAssassinUzi");
    murderer.head = picture("sprRichterMask");
    return true;
  }
  if (instance.name != "objDreamPlayer") return false;
  const auto depth = resources_.object("objPlayerMouseHouse").depth;
  ComaArt art{.speaker = resources_.animation(instance.sprite, draw.depth), .mask = resources_.sprite(instance.mask).mask,
              .legs = resources_.animation("sprLegsHospital", depth), .walk = resources_.animation("sprPWalkHospital", depth),
              .burst = resources_.animation("sprPHeadExplode", depth)};
  for (auto& frame : art.speaker) frame.position = draw.position;
  room_.coma = std::move(art);
  room_.noise = resources_.animation("sprNoise", 0);
  return true;
}

HospitalArt& WalkRoomBuilder::hospital() {
  if (room_.hospital) return *room_.hospital;
  const auto& patient = resources_.object("objPlayerHospital");
  const auto& doctor = resources_.object("objDoctorPatrol");
  const auto& police = resources_.object("objPoliceRead");
  const auto self = [&](std::string_view sprite) { return resources_.animation(sprite, patient.depth); };
  auto& art = room_.hospital.emplace();
  art.walk = self(patient.sprite);
  art.legs = self("sprLegsLimp");
  art.headache = self("sprPHospitalHeadache");
  art.unlock = self("sprPKeyLockOpen");
  art.staffMask = resources_.sprite(doctor.mask).mask;
  art.doctorWalk = resources_.animation(doctor.sprite, doctor.depth);
  art.doctorLegs = resources_.animation("sprELegs", doctor.depth);
  art.doctorPoint = resources_.animation("sprDoctorPoint", doctor.depth);
  art.policeRead = resources_.animation(police.sprite, police.depth);
  art.policePoint = resources_.animation("sprPolicePoint", police.depth);
  art.noise = resources_.animation("sprNoise", 0);
  art.arrow = resources_.animation("sprArrow", patient.depth).front();
  return art;
}

bool WalkRoomBuilder::placeHospital(RoomInstance& instance) {
  if (!inHospital(room_.id)) return false;
  auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth) {
    auto frames = resources_.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
    }
    return frames;
  };
  if (instance.name == "objDoorH" || instance.name == "objDoorV") {
    // The code of the rooms changes the picture of all doors. On the lower floor it gives the upright ones the wrong one.
    instance.sprite = instance.name == "objDoorH" ? "sprHospitalDoorH" : "sprHospitalDoorV";
    instance.mask = instance.sprite;
    return false;
  }
  if (instance.name == "objLockedDoor") {
    hospital().lockedDoor = room_.doors.size();
    return false;
  }
  if (instance.name == "objDoctorPatrol" || instance.name == "objPoliceRead") {
    hospital().staff.push_back({draw.position, instance.placement.direction().value_or(0), instance.name == "objPoliceRead"});
    return true;
  }
  if (instance.name == "objKeycard") {
    auto card = placed(instance.sprite, draw.depth).front();
    // It lies in another direction every time. A fixed one looks the same on every visit.
    card.rotation = 20;
    const auto bounds = placedMask(resources_.sprite(instance.sprite).mask, card);
    hospital().keycard = Keycard{std::move(card), bounds};
    return true;
  }
  if (instance.name == "objDoctorTalk" || instance.name == "objPoliceTalk") {
    auto& talk = hospital().talk;
    if (!talk) talk.emplace();
    (instance.name == "objDoctorTalk" ? talk->doctor : talk->police) = placed(instance.sprite, draw.depth);
    return true;
  }
  if (instance.name == "objHospitalEntranceDoors") {
    const auto bounds = maskBounds(instance);
    hospital().exit = SlidingDoors{placed(instance.sprite, draw.depth), {bounds.left, draw.position.y, bounds.right, draw.position.y + 64}};
    room_.obstacles.push_back(hospital().exit->bounds);
    return true;
  }
  if (instance.name == "objWindowOpen") {
    // This one has been open for a while.
    draw.color = 0x66ffffff;
    return false;
  }
  // The only window that the patient can open.
  if (room_.id == RoomId::HospitalEntrance || instance.name != "objWindowV" || draw.position != glm::vec2(32, 352)) return false;
  const auto depth = resources_.object("objPWalkWindow").depth;
  auto touch = maskBounds(instance);
  room_.obstacles.push_back(touch);
  touch.left += 16;
  touch.right += 16;
  hospital().window = WardWindow{touch, placed(instance.sprite, draw.depth).front(), placed("sprWindowSill", draw.depth).front(),
                                 placed("sprWindowOpen", resources_.object("objWindowOpen").depth), resources_.animation("sprArrow", draw.depth).front(),
                                 draw.position + glm::vec2(16, 16), resources_.animation("sprPExitWindow", depth), resources_.animation("sprPWalkWindow", depth),
                                 resources_.animation("sprEnterWindow", depth)};
  return true;
}

bool WalkRoomBuilder::placeClubOwner(const RoomInstance& instance) {
  if (instance.name != "objClubOwner") return false;
  const auto depth = instance.draw.depth;
  // The source turns him to the door in his room, but draws him in another direction.
  room_.owner = ClubOwnerArt{.position = instance.draw.position, .direction = instance.draw.rotation, .talk = resources_.animation("sprClubOwnerTalk", depth),
                             .fall = resources_.animation(instance.sprite, depth), .finish = resources_.animation("sprClubOwnerDie", resources_.object("objPKillOwner").depth),
                             .corpse = resources_.animation("sprOwnerDead", resources_.object("objDeadBody").depth).front()};
  return true;
}

bool WalkRoomBuilder::placeStation(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, f32 rotation = 0) {
    auto frames = resources_.animation(sprite, draw.depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = rotation;
    }
    return frames;
  };
  if (instance.name == "objMetalDetector") {
    room_.detectors.push_back({placed(instance.sprite).front(), placed("sprMetalDetectorAlarm"), maskBounds(instance)});
    return true;
  }
  const bool keys = instance.name == "objKeys";
  const bool files = instance.name == "objFiles";
  const bool door = instance.name == "objCellDoor";
  if (!keys && !files && !door && instance.name != "objPrisoner") return false;
  if (!room_.prison) room_.prison.emplace();
  auto& prison = *room_.prison;
  // The keys and the files turn by a random angle. A fixed one looks the same on every visit.
  constexpr f32 angle = 20;
  if (keys || files) {
    auto thing = placed(instance.sprite, angle).front();
    const auto bounds = placedMask(resources_.sprite(instance.sprite).mask, thing);
    (keys ? prison.keys : prison.files) = std::move(thing);
    (keys ? prison.keysBounds : prison.filesBounds) = bounds;
    return true;
  }
  if (door) {
    const auto bounds = maskBounds(instance);
    prison.door = room_.doors.size();
    // The prisoner answers to somebody above the door who has passed its left end.
    prison.cell = {488, 192};
    auto leaf = draw;
    resources_.setSprite(leaf, instance.sprite, 0);
    room_.doors.push_back({std::move(leaf), bounds, resources_.sprite(instance.sprite).mask, true, true, true});
    room_.obstacles.push_back(bounds);
    return true;
  }
  const auto art = [&](std::string_view sprite, std::string_view object) { return resources_.animation(sprite, resources_.object(object).depth); };
  prison.prisoner = draw.position;
  prison.prisonerMask = resources_.sprite(instance.sprite).mask;
  prison.walk = art(instance.sprite, "objPrisoner");
  prison.beaten = art("sprAssassinTalk", "objAssassinGround").front();
  prison.shot = art("sprAssassinTalkShot", "objAssassinGround").front();
  prison.strangle = art("sprPStrangleAssassin", "objAssassinDie");
  prison.dead = art("sprAssassinDead", "objDeadBody");
  prison.unlock = art("sprPUnlockDoor", "objPlayerMouse");
  // No wall hides an arrow.
  prison.arrow = art("sprArrow", "objEffectorHouse").front();
  return true;
}

// The flat of the fourteenth chapter and the hall below it.
bool WalkRoomBuilder::placeWardrobe(const RoomInstance& instance) {
  if (room_.id != RoomId::FourteenthHome && room_.id != RoomId::FourteenthHomeHall) return false;
  if (!room_.wardrobe) {
    const auto depth = resources_.object("objPlayerMouseHouse").depth;
    room_.wardrobe = Wardrobe{.gown = resources_.animation("sprPWalkHospital", depth), .legs = resources_.animation("sprLegsHospital", depth)};
  }
  auto& wardrobe = *room_.wardrobe;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth, f32 rotation = 0) {
    auto frames = resources_.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = rotation;
    }
    return frames;
  };
  if (instance.name == "objBackgroundColorClear") {
    room_.gradient = true;
    return true;
  }
  if (instance.name == "objPoliceTape") {
    const auto bounds = maskBounds(instance);
    PoliceTape tape{placed(instance.sprite, draw.depth).front(), placed("sprPoliceTapeRipped", resources_.object("objPoliceTapeRipped").depth).front(),
                    placed("sprPRipPoliceTape", resources_.object("objPlayerRipTape").depth), bounds};
    tape.torn.color = gm::pack(gm::lightGray);
    wardrobe.tape = std::move(tape);
    for (auto* const list : {&room_.obstacles, &room_.lowObstacles, &room_.furniture}) list->push_back(bounds);
    room_.noise = resources_.animation("sprNoise", 0);
    return true;
  }
  if (instance.name == "objLaundryBasket") {
    wardrobe.basket = maskBounds(instance);
    wardrobe.arrow = placed("sprArrow", resources_.object("objEffectorHouse").depth, 90).front();
    return false;
  }
  if (instance.name == "objPlayerPants") {
    wardrobe.trousers = placed(instance.sprite, draw.depth, 200).front();
    return true;
  }
  if (instance.name != "objPlayerJacket") return false;
  wardrobe.jacket = placed(instance.sprite, draw.depth, 70).front();
  wardrobe.jacketBounds = enclosingBox(collisionShape(resources_.sprite(instance.sprite).mask, draw.position, 70));
  return true;
}

bool WalkRoomBuilder::placeMansion(const RoomInstance& instance) {
  if (room_.id != RoomId::MansionHall && room_.id != RoomId::MansionBalcony) return false;
  if (!room_.lastGun) {
    const auto& gun = resources_.object("objBossgun");
    room_.lastGun = LastGunArt{resources_.animation("sprPWalkBossgun", resources_.object("objPlayerMouse").depth),
                               resources_.animation(gun.sprite, gun.depth).front(), resources_.sprite(gun.sprite).mask};
  }
  return room_.id == RoomId::MansionHall ? placeHall(instance) : placeOldMan(instance);
}

bool WalkRoomBuilder::placeHall(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  if (!room_.hall) {
    const auto art = [&](std::string_view sprite, std::string_view object) { return resources_.animation(sprite, resources_.object(object).depth); };
    const auto mask = [&](std::string_view sprite) { return resources_.sprite(sprite).mask; };
    constexpr std::string_view boss = "objBoss4";
    room_.hall = HallArt{
        .idle = art("sprBoss4Idle", boss), .draw = art("sprBoss4GetGuns", boss), .shoot = art("sprBoss4Shoot1", boss), .reload = art("sprBoss4Reload1", boss),
        .hit = art("sprBoss4Hit1", boss), .shootOne = art("sprBoss4Shoot2", boss), .reloadOne = art("sprBoss4Reload2", boss), .hitAgain = art("sprBoss4Hit2", boss),
        .die = art("sprBoss4Die", boss), .bothGunsMask = mask("sprBoss4Shoot1"), .oneGunMask = mask("sprBoss4Shoot2"), .chair = {}, .chairBounds = {}, .panthers = {},
        // A panther gets up from the floor when it attacks.
        .sit = art("sprPantherSit", "objPanther"), .walk = resources_.animation("sprPantherWalk", 0), .run = resources_.animation("sprPantherRun", 0),
        .strikeBack = resources_.animation("sprPantherHitback", 0), .bite = art("sprPantherBite", "objPantherBite"), .dead = art("sprPantherDead", "objDeadBody"),
        .guard = art("sprBodyguardAttack", "objBodyguard"), .guardThrow = art("sprBodyguardThrow", "objBodyguard"), .guardLegs = art("sprBodyguardLegs", "objBodyguard"),
        .guardDown = art("sprBodyguardKnockedOut", "objBodyguard").front(), .guardTurn = art("sprBodyguardTurn", "objBodyguardCrawl"),
        .guardCrawl = art("sprBodyguardCrawl", "objBodyguardCrawl"), .choke = art("sprBodyguardFinish1", "objPKillBodyguard"),
        .bash = art("sprBodyguardFinish2", "objPBodyguardBash"), .guardDead = art("sprBodyguardDead", "objDeadBody").front(),
        .guardMask = mask("sprBodyguardAttack"), .knife = art("sprNinjaKnife", "objBodyguardKnife").front(), .knifeMask = mask("sprNinjaKnife"), .walls = {},
        .phone = {}, .phoneBounds = {}, .call = art("sprPTakePhone", "objPlayerMouse"),
        .arrow = art("sprArrow", "objEffectorHouse").front(), .pool = {}, .glimmer = art("sprGlimmer", "objGlimmer"), .glimmers = {}};
    // The player comes from the stairs of the entrance, which lie below this room.
    room_.spawn = {224, 552};
  }
  auto& hall = *room_.hall;
  if (instance.name == "objPanther") {
    hall.panthers.push_back(draw.position);
  } else if (instance.name == "objBoss4") {
    hall.boss = draw.position;
  } else if (instance.name == "objBodyguard") {
    hall.bodyguard = draw.position;
  } else if (instance.name == "objBoss4Chair") {
    hall.chair = draw;
    resources_.setSprite(hall.chair, instance.sprite, 0);
    hall.chairBounds = maskBounds(instance);
    for (auto* const list : {&room_.obstacles, &room_.lowObstacles, &room_.furniture}) list->push_back(hall.chairBounds);
  } else if (instance.name == "objBossPhone") {
    hall.phone = resources_.animation(instance.sprite, draw.depth);
    for (auto& frame : hall.phone) frame.position = draw.position;
    hall.phoneBounds = maskBounds(instance);
  } else if (instance.name == "objBoss4Pool") {
    hall.pool = maskBounds(instance);
    return false;
  } else if (instance.name == "objFloatingBottle") {
    // It floats in the free water below the table.
    auto bottle = draw;
    resources_.setSprite(bottle, instance.sprite, 0);
    bottle.rotation = 20;
    room_.decorations.push_back({.frames = {std::move(bottle)}, .firstFrame = 0, .frameSpeed = 0,
                                 .drift = Decoration::Drift{0.05F * directionVector(130), {hall.pool.left + 14, hall.pool.top + 76, hall.pool.right - 14, hall.pool.bottom - 12}}});
  } else {
    if (instance.name.starts_with("objWallHeavy")) hall.walls.push_back(maskBounds(instance));
    if (instance.name == "objGlassFloor" || instance.name == "objGlassCross") {
      const bool cross = instance.name == "objGlassCross";
      const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(sparkle_); };
      const auto count = std::lround(below(cross ? 7 : 3));
      const auto side = cross ? 96.0F : 32.0F;
      for (i32 index = 0; index < count; ++index) hall.glimmers.push_back({draw.position + glm::vec2(below(side), below(side)), below(360), below(1'000)});
    }
    return false;
  }
  return true;
}

bool WalkRoomBuilder::placeOldMan(const RoomInstance& instance) {
  // Whoever starts here has been in the hall before.
  room_.spawnInventory.lastGun = true;
  if (instance.name != "objOldman") return false;
  const auto player = resources_.object("objPlayerMouse").depth;
  const auto& picture = resources_.object("objPicture");
  BalconyArt art{.oldMan = instance.draw.position, .talk = resources_.animation(instance.sprite, instance.draw.depth), .death = resources_.animation("sprOldmanDeath", instance.draw.depth),
                 .mask = resources_.sprite(instance.sprite).mask, .shot = resources_.animation("sprPAttackBossgun", player), .throwMask = resources_.animation("sprPThrowMask", player),
                 .masks = resources_.animation("sprMaskDropBack", player), .ending = resources_.animation("sprPEnding", player), .smoke = resources_.animation("sprSmokeHit", -3),
                 .photo = {resources_.animation("sprPhotoFlip1", picture.depth), resources_.animation("sprPhotoFlip2", picture.depth), resources_.animation("sprPhotoFlip3", picture.depth)}};
  for (auto* const frames : {&art.talk, &art.death}) {
    for (auto& frame : *frames) {
      frame.position = instance.draw.position;
      frame.rotation = instance.draw.rotation;
    }
  }
  room_.balcony = std::move(art);
  return true;
}

// The rooms of the biker: his motorcycle, the people whom he asks, and the curtains of the restaurant.
bool WalkRoomBuilder::placeRider(const RoomInstance& instance) {
  if (!withBiker(room_.id)) return false;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite) {
    auto frames = resources_.animation(sprite, draw.depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
    }
    return frames;
  };
  if (instance.name == "objPlayerBiker" || instance.name == "objPlayerBikerHouse" || instance.name == "objMCBartender") {
    const auto& player = resources_.object("objPlayerBiker");
    room_.spawn = draw.position;
    room_.body = resources_.animation(player.sprite, player.depth);
    room_.playerMask = resources_.sprite(player.mask).mask;
    if (instance.name == "objMCBartender") {
      const auto keeperDepth = resources_.object("objBartender").depth;
      room_.bar = BarArt{draw.position, resources_.animation(instance.sprite, draw.depth), resources_.animation("sprMCPushPig", draw.depth),
                         resources_.animation("sprBartender", keeperDepth)};
    }
    return true;
  }
  if (instance.name == "objMCBike") {
    auto destination = destinationPath(directory_, instance.placement);
    if (destination.empty()) throw RuntimeError("A motorcycle needs a destination");
    room_.bike = Bike{placed(instance.sprite).front(), resources_.animation("sprMCGetOnBike", draw.depth), maskBounds(instance), std::move(destination)};
    room_.obstacles.push_back(room_.bike->bounds);
    room_.lowObstacles.push_back(room_.bike->bounds);
    return true;
  }
  if (instance.name == "objSushiGuy") {
    const auto art = [&](std::string_view sprite) { return resources_.animation(sprite, draw.depth); };
    room_.hideout = HideoutArt{draw.position, resources_.sprite(instance.sprite).mask, art(instance.sprite), art("sprSushiGuy"), art("sprSushiGuyHold")};
    return true;
  }
  if (instance.name == "objBannerV") {
    room_.banners.push_back({placed(instance.sprite), maskBounds(instance)});
    return true;
  }
  if (instance.name == "objPimpPhone") {
    placeRiderPhone(instance);
    return true;
  }
  if (placeJanitors(instance)) return true;
  if (instance.name.starts_with("objArcadeLight")) {
    // The lamps of the arcade run through all colors and swell a little. Their other picture darkens the rest of the room.
    constexpr usize colors = 204;
    constexpr f32 swells = 11;
    const auto pictures = placed(instance.sprite);
    std::vector<SpriteDraw> glow(colors, pictures.at(0));
    for (usize index = 0; index < colors; ++index) {
      const auto share = static_cast<f32>(index) / static_cast<f32>(colors);
      const auto value = (180 + 30 * gm::cosine(share * 360 * swells)) / 255;
      glow[index].additive = true;
      glow[index].color = gm::pack(gm::hue(share, 150.0F / 255) * value);
    }
    room_.decorations.push_back({std::move(glow), 0, 0.2F, std::nullopt});
    auto shade = pictures.at(1);
    shade.subtract = true;
    room_.decorations.push_back({{std::move(shade)}, 0, 0, std::nullopt});
    return true;
  }
  return false;
}

// The people of the telephone company, the desk of the executive and the golf bag.
bool WalkRoomBuilder::placePhoneRaid(const RoomInstance& instance) {
  if (room_.id != RoomId::PhoneRaidEntrance && room_.id != RoomId::PhoneRaidOffice) return false;
  const auto& draw = instance.draw;
  const auto art = [&](std::string_view sprite, std::string_view object) { return resources_.animation(sprite, resources_.object(object).depth); };
  const std::array names{std::string_view("objEmployee"), std::string_view("objWorker"), std::string_view("objCEO")};
  if (const auto* const name = std::ranges::find(names, instance.name); name != names.end()) {
    if (!room_.phoneRaid) {
      room_.phoneRaid = PhoneRaidArt{.looks = {{{art("sprEmployeeWalk", names[0]), art("sprEmployeeLegs", names[0]), art("sprEmployeeDead", "objDeadBody")},
                                                {art("sprWorkerWalk", names[1]), art("sprWorkerLegs", names[1]), art("sprWorkerDead", "objDeadBody")},
                                                {art("sprCeoWalk", names[2]), art("sprEFatLegs", names[2]), art("sprCeoDead", "objDeadBody")}}},
                                     .stabbed = art("sprEmployeeThrowingKnife", "objDeadBody"), .mask = resources_.sprite(instance.mask).mask};
      if (room_.id == RoomId::PhoneRaidOffice) {
        const std::string_view intruder = "objPlayerBoss";
        constexpr i32 floorDepth = 1;
        room_.phoneRaid->office = PhoneRaidArt::Office{
            .arrow = resources_.animation("sprArrow", resources_.object("objEffectorHouse").depth).front(),
            .computer = art("sprBoss2Computer", "objPlayerBikerHack"), .kick = art("sprBikerKick", "objPlayerBikerKick"), .legs = art("sprLegs", intruder),
            .walk = art("sprPWalkUnarmed", intruder), .walkClub = art("sprPWalkClub", intruder), .swing = art("sprPAttackClub", intruder),
            .kneel = art("sprPKneel", intruder), .stomped = resources_.animation("sprPStomped", floorDepth), .head = art("sprMasks", intruder).at(richardMask)};
      }
    }
    room_.phoneRaid->people.push_back({static_cast<OfficeRole>(name - names.begin()), draw.position});
    return true;
  }
  if (instance.name == "objGolfBag") {
    golfBag_ = resources_.animation(instance.sprite, draw.depth);
    for (auto& frame : golfBag_) {
      frame.position = draw.position;
      frame.rotation = 20;
    }
    return true;
  }
  if (instance.name != "objCeoTable") return false;
  // The desk is furniture like any other, so the caller goes on with it.
  desk_ = {draw.position, maskBounds(instance)};
  return false;
}

bool WalkRoomBuilder::placeJanitors(const RoomInstance& instance) {
  const auto& draw = instance.draw;
  const auto art = [&](std::string_view sprite) { return resources_.animation(sprite, draw.depth); };
  if (instance.name == "objJanitorNotice") {
    room_.cleaner = CleanerArt{draw.position, art(instance.sprite), art("sprJanitorMop").front(), art("sprJanitorWalk"), art("sprJanitorLegs"), resources_.sprite("sprJanitorWalk").mask};
    // He himself is gone before the biker can touch him.
    room_.obstacles.push_back(placedMask(resources_.sprite("sprJanitorMop").mask, draw));
    room_.lowObstacles.push_back(room_.obstacles.back());
    return true;
  }
  if (instance.name == "objJanitor") {
    if (!room_.janitors) room_.janitors.emplace();
    auto& janitors = *room_.janitors;
    janitors.places.push_back({draw.position, instance.placement.active()});
    janitors.walk = art(instance.sprite);
    janitors.finger = art("sprJanitorFinger");
    janitors.fall = resources_.animation("sprDennisDie", resources_.object("objJanitorDennisDie").depth);
    janitors.finish = resources_.animation("sprJonatanDie", resources_.object("objBikerKillJonatan").depth);
    janitors.mask = resources_.sprite(instance.sprite).mask;
    return true;
  }
  if (instance.name == "objManhole") {
    auto touch = maskBounds(instance);
    const auto middle = glm::vec2(touch.left + touch.right, touch.top + touch.bottom) * 0.5F;
    // He comes from the right. The source asks for his middle in a strip of eight pixels, so he often stood beside it in vain.
    touch.left += 4;
    touch.right += 4;
    room_.hatch = Hatch{.down = true, .position = middle - glm::vec2(3, 0), .touch = touch, .destination = destinationPath(directory_, instance.placement),
                        // The Room Start event of objManhole puts him here.
                        .arrival = {288, 400}, .climb = resources_.animation("sprMCClimbDown", resources_.object("objPlayerBikerHouse").depth),
                        .arrow = art("sprArrow").front()};
    // Its picture and its walls are those of any other thing.
    return false;
  }
  if (instance.name == "objJanitorComputer") {
    auto touch = maskBounds(instance);
    touch.top -= 8;
    touch.bottom -= 8;
    room_.terminal = TerminalArt{draw.position, draw.position - glm::vec2(0, 21), touch, resources_.animation("sprBoss2Computer", resources_.object("objPlayerBikerHouse").depth), art("sprArrow").front()};
    return false;
  }
  return false;
}

void WalkRoomBuilder::placeRiderPhone(const RoomInstance& instance) {
  if (!room_.home) room_.home.emplace();
  auto& home = *room_.home;
  const auto placed = [&](std::string_view sprite) {
    auto frames = resources_.animation(sprite, instance.draw.depth);
    for (auto& frame : frames) frame.position = instance.draw.position;
    return frames;
  };
  home.machine = placed(instance.sprite);
  home.machineOff = placed("sprPimpPhoneOff").front();
  home.machineBounds = maskBounds(instance);
  home.call = resources_.animation("sprMCPickUpPhone", resources_.object("objPlayerBikerHouse").depth);
  home.arrow = resources_.animation("sprArrow", resources_.object("objEffectorHouse").depth);
  room_.obstacles.push_back(home.machineBounds);
}

bool WalkRoomBuilder::placeCar(const RoomInstance& instance) {
  if (instance.name != "objPlayerCarEnter") return false;
  if (room_.car) throw RuntimeError("The Metro walk-through supports one car per room");
  const auto& draw = instance.draw;
  const auto& bottomObject = resources_.object("objCarBottom");
  auto bottom = draw;
  bottom.depth = bottomObject.depth;
  resources_.setSprite(bottom, bottomObject.sprite, 0);
  auto frames = resources_.animation(instance.sprite, draw.depth);
  if (frames.size() != 13) throw RuntimeError("Missing GMX car frames");
  for (auto& frame : frames) {
    frame.position = draw.position;
    frame.rotation = draw.rotation;
    frame.scale = draw.scale;
    frame.color = draw.color;
  }
  auto destination = destinationPath(directory_, instance.placement);
  if (destination.empty() && room_.id != RoomId::Other) throw RuntimeError("A car needs a destination");
  const auto radians = glm::radians(draw.rotation);
  const glm::vec2 boardingDirection{std::round(std::sin(radians)), std::round(std::cos(radians))};
  room_.car = Car{std::move(bottom), std::move(frames), placedMask(resources_.sprite(instance.sprite).mask, draw),
                  std::move(destination), boardingDirection};
  // sprCarMask leaves out the place of the open door.
  constexpr CollisionBox doorway{-7, -23, 20, 16};
  const CollisionBox whole = resources_.sprite(instance.mask).mask;
  room_.car->doorway = placedMask(doorway, draw);
  for (const auto& part : {CollisionBox{whole.left, whole.top, doorway.left, whole.bottom}, CollisionBox{doorway.right, whole.top, whole.right, whole.bottom},
                           CollisionBox{doorway.left, doorway.bottom, doorway.right, whole.bottom}, doorway}) {
    room_.obstacles.push_back(placedMask(part, draw));
    room_.lowObstacles.push_back(placedMask(part, draw));
  }
  return true;
}

bool WalkRoomBuilder::placeSolid(RoomInstance& instance) {
  if (instance.name == "objSacrifice") room_.ritual = Ritual{instance.draw.position};
  if (instance.mask.empty()) return false;
  const bool solid = instance.placement.solid().value_or(instance.object.solid);
  const auto bounds = maskBounds(instance);
  std::vector<CollisionBox> parts{bounds};
  if (const auto halves = cornerCouch(instance.name); !halves.empty()) {
    parts.clear();
    for (const auto& half : halves) parts.push_back(placedMask(half, instance.draw));
  }
  // The tables of the bowling alley. The square ones stand at an angle of 45 degrees, where they are almost round, and a box
  // around them would close the ways between them. The others are as large in every direction that they can look in, so the
  // path behind them stays open.
  if (const bool square = instance.name == "objSquareTable"; square || instance.name == "objLaptopTable") {
    const auto reach = square ? glm::vec2(21) : glm::vec2(11, 24);
    const auto low = instance.draw.position - reach;
    const auto high = instance.draw.position + reach;
    parts = {{low.x, low.y, high.x, high.y}};
  }
  for (const auto& part : parts) {
    if (solid || instance.name.starts_with("objWall")) room_.obstacles.push_back(part);
    if (solid && !resources_.inherits(instance.name, "objSolid")) room_.lowObstacles.push_back(part);
    if (instance.name.starts_with("objWallSoft")) room_.thinWalls.push_back(part);
    if (resources_.inherits(instance.name, "objFurniture")) room_.furniture.push_back(part);
  }

  if (instance.name.starts_with("objRail")) rails_.push_back(bounds);

  const bool card = instance.name == "objLockedDoor";
  const bool horizontal = instance.name == "objDoorH" || instance.name == "objDoorH2";
  const bool mirrored = instance.name == "objDoorH2" || instance.name == "objDoorV2";
  if ((!horizontal && instance.name != "objDoorV" && instance.name != "objDoorV2" && !card) || instance.sprite.empty()) return false;
  const auto frame = instance.placement.frame().value_or(0);
  resources_.setSprite(instance.draw, instance.sprite, std::trunc(frame) == frame ? static_cast<i32>(frame) : 0);
  room_.doors.push_back({instance.draw, bounds, resources_.sprite(instance.mask).mask, horizontal, solid, instance.visible, mirrored, instance.sprite.starts_with("sprBombDoor")});
  if (card) room_.doors.back().openTexture = resources_.animation(instance.sprite, 0).at(1).texture;
  return true;
}

// The posts at the ends of the rails are only tiles in the source, and the player put his shoulder through them.
void WalkRoomBuilder::placeRailPosts(const roomdata::Room& room) {
  // The red post in the picture of the corners.
  constexpr PixelRect picture{16, 0, 8, 8};
  for (const auto* layer : *room.tile_layers()) {
    if (layer->tileset()->string_view() != "tlCorners1") continue;
    for (const auto* tile : *layer->tiles()) {
      const auto source = roomRect(tile->source());
      if (source.x != picture.x || source.y != picture.y || source.width != picture.width || source.height != picture.height) continue;
      const glm::vec2 place(tile->position().x(), tile->position().y());
      const CollisionBox post{place.x, place.y, place.x + static_cast<f32>(picture.width), place.y + static_cast<f32>(picture.height)};
      const auto touches = [&](const CollisionBox& rail) {
        return rail.left <= post.right && rail.right >= post.left && rail.top <= post.bottom && rail.bottom >= post.top;
      };
      if (std::ranges::any_of(rails_, touches)) room_.obstacles.push_back(post);
    }
  }
}

bool WalkRoomBuilder::placeStory(const RoomInstance& instance) {
  if (instance.name == "objLight") {
    const auto* light = instance.placement.light();
    if (!light) throw RuntimeError("A light needs a color and a radius");
    const auto color = light->color();
    room_.lights.push_back({instance.draw.position, glm::vec3(color & 0xffU, color >> 8 & 0xffU, color >> 16 & 0xffU) / 255.0F, light->radius()});
    return true;
  }
  if (inShop(room_.id) && (instance.name == "objNicklasStore" || instance.name == "objSixpack" || instance.name == "objChipsBag" ||
                           instance.name == "objNicklasPizza" || instance.name == "objPizzaTake" ||
                           instance.name == "objNicklasVHS" || instance.name == "objVHSTake" || instance.name == "objNicklasBar" ||
                           instance.name == "objNicklasStoreSpecial" || instance.name == "objAssassinPizza" || instance.name == "objAssassinVHS" ||
                           instance.name == "objAssassinBar")) {
    placeShop(instance);
    return true;
  }
  if (instance.name == "objBoss2Corpse" || instance.name == "objAssassinWait") {
    placeDelusion(instance);
    return true;
  }
  if (room_.id == RoomId::ThirdPizzaShop && instance.name == "objDogPetCorpse") {
    if (!room_.shop) room_.shop.emplace();
    room_.shop->deadMan = instance.draw.position;
    return false;
  }
  if (inShop(room_.id) && (instance.name == "objVictimWall" || instance.name.starts_with("objETaunt"))) {
    placeThreat(instance);
    return true;
  }
  if (atHome(room_.id) && (instance.name == "objAnsweringMachine" || instance.name == "objBox" || paperNote(instance.name))) {
    placeHome(instance);
    return true;
  }
  if (instance.name == "objFatCorpseEat") {
    room_.kitchenCorpse = KitchenCorpse{instance.draw.position};
    return false;
  }
  if (instance.name == "objDeadTable") {
    DeadTable table{resources_.animation(instance.sprite, instance.draw.depth)};
    for (auto& frame : table.frames) frame.position = instance.draw.position;
    room_.deadTable = std::move(table);
    for (auto* const list : {&room_.obstacles, &room_.lowObstacles, &room_.furniture}) list->push_back(maskBounds(instance));
    return true;
  }
  if (instance.name != "objTutorialHobo") return false;
  const auto depth = instance.draw.depth;
  room_.speaker = Speaker{instance.draw.position, resources_.animation(instance.sprite, depth), resources_.animation("sprArrow", depth).front()};
  room_.obstacles.push_back(maskBounds(instance));
  room_.lowObstacles.push_back(maskBounds(instance));
  return true;
}

void WalkRoomBuilder::placeShop(const RoomInstance& instance) {
  if (!room_.shop) room_.shop.emplace();
  auto& shop = *room_.shop;
  const auto& draw = instance.draw;
  shop.arrow = resources_.animation("sprArrow", draw.depth).front();
  const bool pizza = room_.id == RoomId::PizzaShop || room_.id == RoomId::SecondPizzaShop || room_.id == RoomId::ThirdPizzaShop;
  const bool video = room_.id == RoomId::VideoStore || room_.id == RoomId::SecondVideoStore || room_.id == RoomId::ThirdVideoStore;
  if (instance.name == "objSixpack" || instance.name == "objChipsBag" || instance.name == "objPizzaTake" || instance.name == "objVHSTake") {
    // Each gift turns by a random angle. A fixed one looks the same on every visit.
    shop.gift = draw;
    shop.gift.rotation = 20;
    resources_.setSprite(shop.gift, instance.sprite, 0);
    shop.giftBounds = maskBounds(instance);
    shop.giftSide = pizza ? glm::vec2(0, 1) : instance.name == "objChipsBag" ? glm::vec2(-1, 0) : glm::vec2(1, 0);
    return;
  }
  shop.clerk = resources_.animation(instance.sprite, draw.depth);
  for (auto& frame : shop.clerk) frame.position = draw.position;
  const bool bar = room_.id == RoomId::Bar || room_.id == RoomId::SecondBar;
  if (bar) {
    shop.serve = resources_.animation("sprNicklasServe", draw.depth);
    for (auto& frame : shop.serve) frame.position = draw.position;
    const auto& drink = resources_.object("objDrink");
    shop.gift = resources_.animation(drink.sprite, drink.depth).front();
    // The glass slides a little over the bar before it stops here.
    shop.gift.position = draw.position + glm::vec2(-10, 24.5F);
    shop.gift.rotation = 20;
    shop.giftBounds = placedMask(resources_.sprite(drink.sprite).mask, shop.gift);
    shop.giftSide = {0, 1};
  }
  // A stranger stands behind the bar on the third visit.
  const bool facesDown = pizza || bar || instance.name == "objAssassinBar";
  shop.clerkSpeed = instance.name == "objAssassinVHS" ? 0.125F : facesDown ? 0.1F : video ? 0.2F : 0.15F;
  shop.front = facesDown ? glm::vec2(0, 1) : video ? glm::vec2(1, 0) : glm::vec2(0, -1);
  // He looks for the player 32 pixels in front of himself, on the other side of the counter.
  shop.counter = maskBounds(instance);
  const auto reach = 32.0F * shop.front;
  shop.counter = {shop.counter.left + reach.x, shop.counter.top + reach.y, shop.counter.right + reach.x, shop.counter.bottom + reach.y};
}

void WalkRoomBuilder::placeHome(const RoomInstance& instance) {
  if (!room_.home) room_.home.emplace();
  auto& home = *room_.home;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite, i32 depth, f32 angle) {
    auto frames = resources_.animation(sprite, depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = angle;
    }
    return frames;
  };
  // objEffectorHouse draws the arrows over everything in the room.
  home.arrow = resources_.animation("sprArrow", resources_.object("objEffectorHouse").depth);
  if (instance.name == "objAnsweringMachine") {
    home.machine = placed("sprDrawersH24Phone", draw.depth, 0);
    home.machineOff = placed("sprDrawersH24PhoneOff", draw.depth, 0).front();
    home.machineBounds = maskBounds(instance);
    home.call = resources_.animation("sprPTakePhone", resources_.object("objPlayerMouseHouse").depth);
    room_.obstacles.push_back(home.machineBounds);
    room_.lowObstacles.push_back(home.machineBounds);
    room_.furniture.push_back(home.machineBounds);
    return;
  }
  // objBox and the papers turn by a random angle. A fixed one looks the same on every visit.
  constexpr f32 angle = 20;
  if (const auto note = paperNote(instance.name)) {
    auto sheet = placed(instance.sprite, draw.depth, note == HomeNote::PoliceFiles ? 0 : angle).front();
    const auto bounds = placedMask(resources_.sprite(instance.sprite).mask, sheet);
    home.papers.push_back({*note, std::move(sheet), bounds});
    return;
  }
  home.box = placed("sprBox", draw.depth, angle).front();
  home.openBox = placed("sprBoxOpen", draw.depth, angle);
  home.boxBounds = placedMask(resources_.sprite("sprBox").mask, home.box);
}

// objVictimWall and the men around him. The clerk of this store keeps the player busy while they kill him.
void WalkRoomBuilder::placeThreat(const RoomInstance& instance) {
  if (!room_.shop) room_.shop.emplace();
  auto& shop = *room_.shop;
  const auto& draw = instance.draw;
  const bool victim = instance.name == "objVictimWall";
  const auto placed = [&](std::string_view sprite) {
    auto frames = resources_.animation(sprite, draw.depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
    }
    return frames;
  };
  auto frames = placed(instance.sprite);
  if (victim) {
    // He has two ways to squirm and waits between them.
    frames.insert(frames.end(), static_cast<usize>(instance.pause * instance.frameSpeed), SpriteDraw(frames.front()));
    const auto other = placed("sprVictimWall2");
    frames.insert(frames.end(), other.begin(), other.end());
    room_.decorations.push_back({.frames = placed("sprVictimDead"), .firstFrame = 0, .frameSpeed = 0, .shadow = instance.shadow,
                                 .scene = Decoration::Scene::Murder});
  }
  // Each of them starts at his own time.
  const auto start = victim ? 0.0F : static_cast<f32>(shop.gang.size() * 7);
  room_.decorations.push_back({.frames = std::move(frames), .firstFrame = start, .frameSpeed = instance.frameSpeed, .shadow = instance.shadow,
                               .pause = instance.pause, .scene = Decoration::Scene::Threat, .smokes = instance.name == "objETauntSmoke"});
  const auto bounds = maskBounds(instance);
  room_.obstacles.push_back(bounds);
  room_.lowObstacles.push_back(bounds);
  shop.gang.push_back(bounds);
  if (victim) shop.victim = bounds;
}

void WalkRoomBuilder::placeDelusion(const RoomInstance& instance) {
  if (!room_.delusion) room_.delusion.emplace();
  auto& art = *room_.delusion;
  room_.noise = resources_.animation("sprNoise", 0);
  const bool stranger = instance.name == "objAssassinWait";
  auto& frames = stranger ? art.stranger : art.corpse;
  frames = resources_.animation(instance.sprite, instance.draw.depth);
  for (auto& frame : frames) frame.position = instance.draw.position;
  if (!stranger) return;
  art.strangerBounds = maskBounds(instance);
  room_.obstacles.push_back(art.strangerBounds);
  room_.lowObstacles.push_back(art.strangerBounds);
}

bool WalkRoomBuilder::placeWeapon(const RoomInstance& instance) {
  if (instance.name == "objWeapon") {
    room_.randomWeapons.push_back({instance.draw.position, {}, instance.draw.depth});
    return true;
  }
  if (instance.name != "objSpecificWeapon") return false;
  if (const auto* choices = instance.placement.frame_choices()) {
    auto& place = room_.randomWeapons.emplace_back(instance.draw.position);
    place.depth = instance.draw.depth;
    for (const auto frame : *choices) place.kinds.push_back(static_cast<WeaponKind>(frame));
    return true;
  }
  const auto kind = static_cast<WeaponKind>(instance.frame);
  constexpr std::array known{WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::Uzi, WeaponKind::SubmachineGun, WeaponKind::Bat, WeaponKind::Cue, WeaponKind::Crowbar, WeaponKind::Pan, WeaponKind::BoilingPot, WeaponKind::Pot, WeaponKind::Trophy};
  if (!std::ranges::contains(known, kind)) throw RuntimeError("Unsupported weapon on the floor: {}", instance.frame);
  room_.weapons.push_back({kind, instance.draw.position, 0, 0, static_cast<f32>(room_.weapons.size()) * 137, 1, 1,
                           magazine(kind), false, instance.draw.depth});
  return true;
}

bool WalkRoomBuilder::placeGlass(const RoomInstance& instance) {
  const bool upright = instance.name == "objGlassPanelV";
  if (!upright && instance.name != "objGlassPanelH") return false;
  GlassPanel panel{.intact = instance.draw, .broken = instance.draw, .bounds = maskBounds(instance)};
  resources_.setSprite(panel.intact, instance.sprite, 0);
  resources_.setSprite(panel.broken, upright ? "sprGlassPanelBrokenV" : "sprGlassPanelBrokenH", 0);
  room_.obstacles.push_back(panel.bounds);
  room_.lowObstacles.push_back(panel.bounds);
  room_.glass.push_back(std::move(panel));
  return true;
}

bool WalkRoomBuilder::placeDecoration(const RoomInstance& instance) {
  if (instance.name == "objToken") {
    auto frames = resources_.animation(instance.sprite, instance.draw.depth);
    for (auto& frame : frames) frame.position = instance.draw.position;
    const auto letter = instance.placement.letter();
    if (letter < 0 || static_cast<usize>(letter) >= letterCount) throw RuntimeError("Unknown hidden letter: {}", letter);
    room_.token = HiddenToken{static_cast<usize>(letter), std::move(frames),
                              placedMask(resources_.sprite(instance.sprite).mask, instance.draw)};
    return true;
  }
  // The player reaches a little ahead of himself for the mask of Earl. On the other two bodies he has to stand.
  struct Corpse {
    std::string_view object;
    i32 mask;
    f32 reach;
  };
  constexpr std::array corpses{Corpse{"objWalrusDead", earlMask, 8}, Corpse{"objLocustDead", carlMask, 0}, Corpse{"objCobraDead", jakeMask, 0}};
  if (const auto* const corpse = std::ranges::find(corpses, instance.name, &Corpse::object); corpse != corpses.end()) {
    HiddenMask find{corpse->mask, instance.draw, instance.draw, maskBounds(instance), corpse->reach};
    resources_.setSprite(*find.body, instance.sprite, 0);
    resources_.setSprite(find.head, instance.sprite, 1);
    room_.hiddenMasks.push_back(std::move(find));
    return true;
  }
  if (instance.name == "objAquarium") {
    const auto placed = [&](std::string_view sprite, i32 depth, u32 color) {
      auto frames = resources_.animation(sprite, depth);
      for (auto& frame : frames) {
        frame.position = instance.draw.position;
        frame.rotation = instance.draw.rotation;
        frame.color = color;
      }
      return frames;
    };
    room_.aquariums.push_back({placed(instance.sprite, instance.draw.depth, 0xffffffff),
                               placed("sprAquariumBreak", resources_.object("objAquariumBreak").depth, 0xffffffff),
                               placed("sprAquariumWater", resources_.object("objAquariumWater").depth, 0x80ffffff), maskBounds(instance)});
    return true;
  }
  if (!instance.visible) return false;
  const auto& draw = instance.draw;
  const auto placed = [&](std::string_view sprite) {
    auto frames = resources_.animation(sprite, draw.depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
      frame.scale = draw.scale;
      frame.color = draw.color;
    }
    return frames;
  };
  // Glass and lamps that change their color. Each frame of the long animation has its own one.
  const auto addGlow = [&](std::string_view sprite, usize count, auto&& colorOf) {
    const auto pictures = placed(sprite);
    std::vector<SpriteDraw> glow;
    for (usize index = 0; index < count; ++index) {
      auto& frame = glow.emplace_back(pictures[index % pictures.size()]);
      frame.additive = true;
      frame.color = colorOf(static_cast<f32>(index) / static_cast<f32>(count));
    }
    room_.decorations.push_back({std::move(glow), 0, 0.2F, std::nullopt});
  };
  const auto neon = [](f32 share) { return gm::pack(glm::mix(gm::fuchsia, gm::aqua, 0.5F + 0.5F * gm::cosine(share * 360))); };
  if (instance.name == "objBarRegister") addGlow("sprBarRegisterGlow", 144, neon);
  if (instance.name == "objBarShelf") addGlow("sprBarShelfGlow", 144, neon);
  if (instance.name == "objPornLight") {
    // A triangle of light with 35 degrees to each side. The fourth corner is as black as the two far ones.
    constexpr f32 length = 28;
    constexpr f32 turn = glm::radians(70.0F);
    const auto bright = gm::pack(glm::mix(gm::gray, gm::darkGray, 0.15F));
    constexpr u32 black = 0xff000000;
    SpriteDraw light{.texture = additiveTexture, .source = {0, 0, 1, 1}, .position = draw.position, .scale = {length, length * std::sin(turn)},
                     .rotation = draw.rotation + 35, .depth = draw.depth, .corners = std::array{bright, black, black, black},
                     .slant = length * std::cos(turn)};
    room_.decorations.push_back({{std::move(light)}, 0, 0, std::nullopt});
  }
  if (instance.name == "objPeterCloset") {
    // A light runs through all colors in eight and a half seconds.
    constexpr usize colors = 102;
    const auto hue = [](usize index) {
      const auto share = static_cast<f32>(index) / static_cast<f32>(colors);
      const auto channel = [&](f32 shift) { return std::clamp(std::abs(std::fmod(share + shift, 1.0F) * 6 - 3) - 1, 0.0F, 1.0F); };
      return gm::pack({channel(1), channel(2.0F / 3), channel(1.0F / 3)});
    };
    for (const bool glow : {false, true}) {
      const auto picture = glow ? placed("sprClosetGlow").front() : placed(instance.sprite).at(1);
      std::vector<SpriteDraw> frames(colors, picture);
      for (usize index = 0; index < colors; ++index) {
        frames[index].color = hue(index);
        frames[index].additive = glow;
      }
      room_.decorations.push_back({std::move(frames), 0, 0.2F, std::nullopt});
    }
  }
  if (instance.name == "objSecretSewerShadow" || instance.name == "objSewerShadow") {
    auto shade = placed(instance.sprite).front();
    shade.subtract = true;
    room_.decorations.push_back({{std::move(shade)}, 0, 0, std::nullopt});
    return true;
  }
  if (instance.name == "objProjectorLight") {
    // It darkens the room around the ray of the projector, and each picture is a little different.
    const auto pictures = placed(instance.sprite);
    constexpr usize flickers = 60;
    std::vector<SpriteDraw> frames;
    for (usize index = 0; index < flickers; ++index) {
      auto& frame = frames.emplace_back(pictures[index % pictures.size()]);
      frame.subtract = true;
      frame.color = gm::pack(gm::white * (1 - 0.05F * std::fmod(static_cast<f32>(index) * 0.618F, 1.0F)));
    }
    room_.decorations.push_back({std::move(frames), 0, 1, std::nullopt});
    return true;
  }
  if (instance.name == "objSurveillanceCamera") {
    auto camera = placed("sprCamera").front();
    camera.position += 5.0F * directionVector(draw.rotation);
    room_.decorations.push_back({{std::move(camera)}, 0, 0, std::nullopt, 0, static_cast<i32>(room_.decorations.size()) * 137});
  }
  if (instance.frameSpeed == 0) return false;
  auto frames = placed(instance.sprite);
  if (frames.empty()) return false;
  if (instance.name.starts_with("objSewerWater")) {
    for (auto& frame : frames) frame.color = 0x99ffffff;
  }
  if (instance.name == "objNigelScream") {
    // He screams once in ten seconds and talks in between.
    const auto talk = placed("sprNigelTalk");
    while (frames.size() < 90) frames.push_back(talk[frames.size() % talk.size()]);
  }
  if (instance.name == "objMCDate") {
    const auto pictures = frames;
    for (i32 round = 1; round < 4; ++round) std::ranges::copy(pictures, std::back_inserter(frames));
  }
  if (instance.name == "objEirik") {
    const auto pictures = std::exchange(frames, {});
    for (const i32 index : {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 1}) {
      frames.push_back(pictures[static_cast<usize>(index)]);
    }
  }
  room_.decorations.push_back({std::move(frames), instance.frame, instance.frameSpeed, instance.shadow, instance.pause});
  if (instance.name == "objBrandon") room_.decorations.back().smokes = true;
  if (instance.name == "objPizzaDisplay") {
    auto glass = room_.decorations.back().frames.front();
    resources_.setSprite(glass, "sprPizzaGlass", 0);
    glass.color = 0x80ffffff;
    room_.decorations.push_back({{std::move(glass)}, 0, 0.2F, std::nullopt});
  }
  // The grate of the pipe hides the beginning of the water.
  if (instance.name == "objSewerFall1" || instance.name == "objSewerFall2") {
    room_.decorations.push_back({{placed(instance.object.sprite).front()}, 0, 0, std::nullopt});
  }
  if (instance.name == "objClawMachine") {
    auto glass = placed("sprClawMachineGlass").front();
    glass.color = 0x4cffffff;
    room_.decorations.push_back({{std::move(glass)}, 0, 0, std::nullopt});
  }
  if (instance.name == "objJukebox") {
    // All hues, as make_color_hsv gives them.
    addGlow("sprJukeboxGlow", 408, [](f32 share) {
      const auto channel = [&](f32 shift) { return std::clamp(std::abs(std::fmod(share * 8 + shift, 1.0F) * 6 - 3) - 1, 0.0F, 1.0F); };
      return gm::pack({channel(1), channel(2.0F / 3), channel(1.0F / 3)});
    });
    auto glass = placed("sprJukeGlass");
    glass.front().color = 0x40ffffff;
    room_.decorations.push_back({{std::move(glass.front())}, 0, 0, std::nullopt});
  }
  if (instance.name == "objNeonSign") {
    auto glow = resources_.animation("sprSignGlow", draw.depth);
    for (auto& frame : glow) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
      frame.additive = true;
    }
    room_.decorations.push_back({std::move(glow), 0, 0.2F, std::nullopt});
  }
  return true;
}

// Nobody gets to a place where the player cannot follow him. Then the mission could not end.
void WalkRoomBuilder::closeHouse() {
  // objTeleporter and objTransitioner are solid for everybody while somebody is alive.
  for (const auto& stairs : room_.stairs) room_.enemyFences.push_back(stairs.trigger);
  if (!inSauna(room_.id)) return;
  for (const auto& stairs : room_.stairs) {
    // A door behind each of the stairs leads out of the house. The source locks only one of the six.
    for (auto& door : room_.doors) {
      const auto way = door.draw.position - stairs.arrow.position;
      const auto along = way.x * stairs.direction.x + way.y * stairs.direction.y;
      const auto aside = std::abs(way.x * stairs.direction.y) + std::abs(way.y * stairs.direction.x);
      if (door.solid || along <= 0 || along > 100 || aside > 80) continue;
      door.solid = true;
      room_.obstacles.push_back(door.bounds);
    }
  }
}

void WalkRoomBuilder::loadActors(std::span<const ActorArt> actors) {
  for (const auto& actor : actors) {
    const auto& object = resources_.object(actor.object);
    const auto& mask = resources_.sprite(object.mask.empty() ? actor.sprite : std::string_view(object.mask)).mask;
    room_.enemyAssets.actors[static_cast<usize>(actor.actor)] = {resources_.animation(actor.sprite, object.depth), mask, actor.legs};
  }
}

void WalkRoomBuilder::loadBriefcaseArt() {
  const auto& object = resources_.object("objBriefcase");
  room_.briefcaseArt = BriefcaseArt{resources_.animation(object.sprite, object.depth).front(),
                                    resources_.animation("sprArrow", object.depth).front(),
                                    resources_.sprite(object.sprite).mask};
}

void WalkRoomBuilder::loadPlayerArt() {
  auto& assets = room_.enemyAssets;
  assets.weapons = resources_.animation("sprWeapons", resources_.object("objWeaponThrow").depth);
  assets.weaponMask = resources_.sprite("sprWeaponMask").mask;
  // GMX sprWeapons uses a separate collision mask for each frame.
  assets.bulletMask = resources_.sprite("sprBullet").mask;
  struct WeaponName {
    WeaponKind kind;
    std::string_view name;
  };
  constexpr std::array<WeaponName, weaponSlots - 1> weapons{{
      {WeaponKind::Rifle, "M16"}, {WeaponKind::Shotgun, "Shotgun"}, {WeaponKind::Club, "Club"}, {WeaponKind::Pipe, "Pipe"},
      {WeaponKind::Bat, "Bat"}, {WeaponKind::Knife, "Knife"}, {WeaponKind::DoubleBarrel, "DoubleBarrel"}, {WeaponKind::Pistol, "Silencer"},
      {WeaponKind::Uzi, "Uzi"}, {WeaponKind::SubmachineGun, "MP5"}, {WeaponKind::Cue, "Pool"}, {WeaponKind::BrokenCue, "PoolBroke"}, {WeaponKind::Axe, "Axe"}, {WeaponKind::NightStick, "NightStick"}, {WeaponKind::Crowbar, "Crowbar"}, {WeaponKind::Drill, "Drill"}, {WeaponKind::Pan, "Pan"}, {WeaponKind::BoilingPot, "BoilingPot"}, {WeaponKind::Pot, "Pot"}, {WeaponKind::SilencedUzi, "SilencedUzi"}, {WeaponKind::Trophy, "Trophy"}, {WeaponKind::ThrowingKnife, "Throw"}}};
  for (const auto& [kind, name] : weapons) {
    assets.weaponHitMasks[weaponSlot(kind)] = opaqueBounds(AtlasIndex::of(directory_.parent_path()), assets.weapons.at(static_cast<usize>(kind)));
  }
  assets.waterMask = resources_.sprite("sprBloodDrop2").mask;

  const auto deadDepth = resources_.object("objPlayerDead").depth;
  room_.deathFrames = {resources_.animation("sprPBackBlunt", deadDepth), resources_.animation("sprPFrontBlunt", deadDepth),
                       resources_.animation("sprPBackCut", deadDepth), resources_.animation("sprPBackShotgun", deadDepth),
                       resources_.animation("sprPBackMachinegun", deadDepth), resources_.animation("sprPBackEaten", deadDepth),
                       resources_.animation("sprPDeadExploded", resources_.object("objPlayerBombDead").depth),
                       resources_.animation("sprPBackCar", deadDepth), resources_.animation("sprPBackNinjaKnife", deadDepth)};

  const auto depth = room_.body.front().depth;
  room_.legs = resources_.animation("sprLegs", depth);
  room_.masks = resources_.animation("sprMasks", depth);
  room_.maskSlip = resources_.animation("sprPMaskSlip", depth);
  constexpr std::array covers{std::pair{richardMask, "sprRoosterMask"}, std::pair{rasmusMask, "sprOwlMask"}, std::pair{tonyMask, "sprTigerMask"},
                              std::pair{aubreyMask, "sprPigMask"}, std::pair{donJuanMask, "sprHorseMask"},
                              std::pair{grahamMask, "sprRabbitMask"}, std::pair{dennisMask, "sprWolfMask"}, std::pair{georgeMask, "sprGiraffeMask"}, std::pair{tedMask, "sprCollieMask"},
                              std::pair{rufusMask, "sprElephantMask"}, std::pair{ramiMask, "sprCamelMask"}, std::pair{willemMask, "sprMonkeyMask"}, std::pair{peterMask, "sprUnicornMask"}, std::pair{oscarMask, "sprMoleMask"},
                              std::pair{earlMask, "sprWalrusMask"}, std::pair{jonesMask, "sprCrocodileMask"}, std::pair{carlMask, "sprLocustMask"}, std::pair{jakeMask, "sprCobraMask"},
                              std::pair{zackMask, "sprFrogMask"}, std::pair{rickMask, "sprFoxMask"}, std::pair{brandonMask, "sprPantherMask"}, std::pair{charlieMask, "sprOctopusMask"},
                              std::pair{louieMask, "sprChamelionMask"}, std::pair{philMask, "sprFishMask"}, std::pair{nigelMask, "sprBatMask"},
                              std::pair{richterMask, "sprRatMask"}};
  for (const auto& [mask, sprite] : covers) room_.maskSlipCovers[static_cast<usize>(mask)] = resources_.animation(sprite, depth);
  room_.bagWalk = resources_.animation("sprPWalkBag", depth);
  room_.bagAttack = resources_.animation("sprPAttackBag", depth);
  room_.bagExecution = resources_.animation("sprPBagKill", resources_.object("objPBluntKill").depth);
  room_.attacks[0] = resources_.animation("sprPAttackPunch", depth);
  room_.executions[0] = resources_.animation("sprPAttackBash", resources_.object("objEnemyBash").depth);
  room_.heldKnife = resources_.animation("sprThrowWeapons", depth).at(7);
  room_.bullet = resources_.animation("sprBullet", resources_.object("objBullet").depth);
  const auto shieldDepth = resources_.object("objPlayerShieldMouse").depth;
  room_.throat = resources_.animation("sprPAttackThroat", resources_.object("objPAttackThroat").depth);
  room_.snap = resources_.animation("sprPAttackSnap", resources_.object("objPAttackSnap").depth);
  room_.secondBarrel = resources_.animation("sprPAttackDoubleBarrel2", depth);
  room_.water = resources_.animation("sprBloodDrop2", resources_.object("objPWater").depth);
  for (const auto& [kind, name] : weapons) {
    const auto slot = weaponSlot(kind);
    const bool tool = kind >= WeaponKind::Crowbar && kind <= WeaponKind::Pot && kind != WeaponKind::Trophy;
    const auto* const execution = kind == WeaponKind::Knife ? "objPKnifeKill" : kind == WeaponKind::BoilingPot ? "objPBoilingPotKill" :
                                  kind == WeaponKind::Cue ? "objPPoolKill" : kind == WeaponKind::BrokenCue ? "objPBrokenPoolKill" :
                                  kind == WeaponKind::Axe ? "objPAxeKill" : kind == WeaponKind::Drill ? "objPDrillKill" : "objPBluntKill";
    room_.armedWalks[slot] = resources_.animation(fmt::format("sprPWalk{}", name), depth);
    room_.attacks[slot] = resources_.animation(fmt::format("sprPAttack{}{}", name, name == "DoubleBarrel" ? "1" : ""), depth);
    if (oneHanded(kind)) {
      const auto held = [&](std::string_view action) { return resources_.animation(fmt::format("sprPHumanShield{}{}", name, action), shieldDepth); };
      const bool twoBarrels = kind == WeaponKind::DoubleBarrel;
      room_.shields[slot] = {held(""), held(twoBarrels ? "Shoot1" : "Shoot"), held(twoBarrels ? "Shoot2" : "Shoot"),
                             resources_.animation(fmt::format("sprShieldSnap{}", name), shieldDepth)};
    }
    // Nobody is on the floor where these knives are.
    if (isGun(kind) || kind == WeaponKind::ThrowingKnife) continue;
    room_.executions[slot] = resources_.animation(kind == WeaponKind::BrokenCue ? "sprPBrokenPoolKill" : tool ? fmt::format("sprPKill{}", name) : fmt::format("sprP{}Kill", name), resources_.object(execution).depth);
  }
}

void WalkRoomBuilder::loadRiderArt() {
  const auto depth = room_.body.front().depth;
  const auto self = [&](std::string_view sprite) { return resources_.animation(sprite, depth); };
  const auto kill = [&](std::string_view sprite, std::string_view object) { return resources_.animation(sprite, resources_.object(object).depth); };
  room_.rider = RiderArt{.armed = self("sprBoss2WalkCleaver"), .unarmed = self("sprBoss2Walk"), .bare = self("sprMCWalkNoHelmet"), .helmet = self("sprMCPutOnHelmet"),
                         .swing = self("sprBoss2AttackCleaver"), .toss = self("sprBoss2ThrowKnife"), .slit = kill("sprMCKillCut", "objMCKnifeKill"),
                         .chop = kill("sprMCKillChop", "objMCChopKill"), .stomp = kill("sprMCKillStomp", "objMCStompKill"),
                         .knife = resources_.animation("sprBikerKnife", resources_.object("objThrowingKnife").depth).front(), .knifeMask = resources_.sprite("sprBikerKnife").mask};
  room_.legs = self("sprBikerLegs");
  room_.spawnInventory.knives = riderKnives;
  const auto deadDepth = resources_.object("objPlayerDead").depth;
  constexpr std::array<std::string_view, 6> deaths{"sprMCBackBlunt", "sprMCFrontBlunt", "sprMCBackCut", "sprMCBackShotgun", "sprMCBackMachinegun", "sprMCDeadDog"};
  for (usize index = 0; index < deaths.size(); ++index) room_.deathFrames[index] = resources_.animation(deaths[index], deadDepth);
  if (room_.enemies.empty()) return;
  // His boot and his cleaver leave these bodies instead of the ones from an axe and a club.
  loadActors(std::array{ActorArt{EnemySprite::Hewn, "objDeadBody", "sprEHeadStomp", false}, ActorArt{EnemySprite::BluntKill, "objDeadBody", "sprEChopKill", false}});
}

void WalkRoomBuilder::loadEffectArt() {
  const auto load = [&](EffectSprite effect, std::string_view sprite, std::string_view object) {
    room_.effectArt[static_cast<usize>(effect)] = resources_.animation(sprite, resources_.object(object).depth);
  };
  load(EffectSprite::BloodDrop, "sprBloodDrop", "objBloodDrop");
  load(EffectSprite::BloodSpray, "sprBloodSplatSmall", "objBloodDrop");
  load(EffectSprite::BloodSmoke, "sprBloodSmoke", "objBloodSmoke");
  load(EffectSprite::BloodStain, "sprBloodSplat", "objBloodSplat");
  load(EffectSprite::BloodPool, "sprBloodPool", "objBloodPool");
  load(EffectSprite::ShortSquirt, "sprBloodSquirt1", "objBloodSquirt");
  load(EffectSprite::LongSquirt, "sprBloodSquirt2", "objBloodSquirt");
  load(EffectSprite::Smoke, "sprSmokeHit", "objSmokeHit");
  load(EffectSprite::Vomit, "sprVomit", "objVomit");
  load(EffectSprite::Shell, "sprShotgunShell", "objShell");
  load(EffectSprite::RifleShell, "sprM16Shell", "objShell");
  load(EffectSprite::PistolShell, "sprUziShell", "objShell");
  load(EffectSprite::Steam, "sprSteamSmoke", "objSteam");
  load(EffectSprite::Puddle, "sprWaterPuddle", "objWaterPuddle");
  load(EffectSprite::Shard, "sprShards", "objShard");
  load(EffectSprite::Impact, "sprHit", "objHit");
  load(EffectSprite::Debris, "sprDebris", "objDoorDebris");
  load(EffectSprite::GoreDrop, "sprBloodDrop2", "objBloodDrop2");
  load(EffectSprite::GoreSmoke, "sprBloodSmoke2", "objBloodSmoke2");
  load(EffectSprite::GoreHit, "sprBloodHit1", "objBloodHit");
  load(EffectSprite::GoreStain, "sprBloodSplat2", "objBloodSplat2");
  load(EffectSprite::Skin, "sprSkinPiece2", "objSkinPiece2");
  load(EffectSprite::Brains, "sprBrains2", "objBrains2");
  load(EffectSprite::BrainChunk, "sprBrainChunk2", "objBrainChunk2");
  load(EffectSprite::Guts, "sprGuts2", "objGuts2");
  load(EffectSprite::GoreCut, "sprCut", "objBloodCut");
  load(EffectSprite::BulletWound, "sprBulletHit", "objBulletHit");
  load(EffectSprite::Limb, "sprEBackSlashedPiece", "objBodyPart");
  load(EffectSprite::Head, "sprFatmanHead", "objBodyPart");
  load(EffectSprite::EmployeePiece, "sprEmployeeDeadPiece", "objBodyPart");
  load(EffectSprite::Helmet, "sprHelmetBroken", "objMCHelmet");
  load(EffectSprite::BrokenCleaver, "sprCleaverDrop", "objMCHelmet");
  load(EffectSprite::WallDebris, "sprWallDebris", "objDebris");
  load(EffectSprite::LargeFlame, "sprFlameBig", "objFlameParticle");
  load(EffectSprite::SmallFlame, "sprFlameSmall1", "objFlameParticle");
  load(EffectSprite::TinyFlame, "sprFlameSmall2", "objFlameParticle");
  load(EffectSprite::Scorch, "sprBombGround", "objBombGround");
  load(EffectSprite::PoliceHat, "sprPoliceHat", "objPoliceHat");
  load(EffectSprite::InspectorHat, "sprInspectorHat", "objPoliceHat");
  load(EffectSprite::Spark, "sprSpark1", "objSpark1");
  load(EffectSprite::SparkDust, "sprSpark2", "objSpark2");
  // The flash of the sparks shrinks in ten steps.
  room_.effectArt[static_cast<usize>(EffectSprite::SparkLight)].assign(
      10, {.texture = lightTexture, .origin = glm::vec2(static_cast<f32>(lightTextureSize) * 0.5F), .depth = resources_.object("objElectricLight").depth});
  load(EffectSprite::Sword, "sprBGSword", "objMCHelmet");
  load(EffectSprite::RiderHelmet, "sprMCHelmet", "objMCHelmet");
  load(EffectSprite::JanitorCap, "sprJanitorCap", "objMCHelmet");
  load(EffectSprite::Magazine, "sprMag", "objClip");
  load(EffectSprite::Bottle, "sprBreakingBottle", "objWineBottle");
  load(EffectSprite::Tray, "sprFoodTray", "objFoodTray");
  load(EffectSprite::CellPhone, "sprCellPhone", "objCellPhone");
  load(EffectSprite::Glasses, "sprOwnerGlasses", "objMCHelmet");
  load(EffectSprite::MaskFront, "sprMaskDropFront", "objMaskDrop");
  load(EffectSprite::MaskBack, "sprMaskDropBack", "objMaskDrop");
}

void WalkRoomBuilder::loadHudArt() {
  const auto root = directory_.parent_path();
  room_.hudArt = {.points = loadFont(root, "fntPointShow"), .banner = loadFont(root, "fntCheckpoint"),
                  .score = loadFont(root, "fntScore"), .scoreRising = loadFont(root, "fntScoreUpdate"),
                  .title = loadFont(root, "fntDate"), .menu = loadFont(root, "fntMenu"),
                  .description = loadFont(root, "fntDescription"), .cursor = resources_.animation("sprCursor", 0),
                  .actions = resources_.animation("sprCursorAction", 0),
                  .masks = resources_.animation("sprMasksBig", 0),
                  .phoneLine = resources_.animation("sprPhoneLine", 0).front(),
                  .faces = {resources_.animation("sprHoboFace", 0), resources_.animation("sprDreamPeople", 0),
                            resources_.animation("sprPhone", 0), resources_.animation("sprMaskLetter", 0),
                            resources_.animation("sprNicklasStoreFace", 0), resources_.animation("sprForms", 0),
                            resources_.animation("sprNicklasPizzaFace", 0), resources_.animation("sprClueBig", 0),
                            resources_.animation("sprNicklasVideoFace", 0), resources_.animation("sprBlackGuy", 0),
                            resources_.animation("sprBlackGuyHurt", 0), resources_.animation("sprGirlfriendFace", 0),
                            resources_.animation("sprNicklasBarFace", 0), resources_.animation("sprCrocodileFace", 0),
                            resources_.animation("sprDennisFace", 0), resources_.animation("sprJonatanFace", 0),
                            resources_.animation("sprBiker", 0), resources_.animation("sprBikerHurt", 0),
                            resources_.animation("sprBikerDestroyedFace", 0), resources_.animation("sprAssassinBloodyFace", 0),
                            resources_.animation("sprDogCorpseFace", 0), resources_.animation("sprDogFace", 0),
                            resources_.animation("sprFatCorpseFace", 0), resources_.animation("sprDeadGuyFace", 0), resources_.animation("sprBoss3Face", 0),
                            resources_.animation("sprAssassinRatFace", 0), resources_.animation("sprGirlfriendDeadFace", 0),
                            resources_.animation("sprDoctorFace", 0), resources_.animation("sprPoliceFace", 0),
                            resources_.animation("sprChiefFace", 0), resources_.animation("sprAssassinFace", 0), resources_.animation("sprAssassinBruisedFace", 0),
                            resources_.animation("sprFilesBig", 0), resources_.animation("sprClubOwnerFace", 0), resources_.animation("sprClubOwnerScaredFace", 0),
                            resources_.animation("sprBoss4Face", 0), resources_.animation("sprBoss4CrazyFace", 0),
                            resources_.animation("sprBodyguardFace", 0), resources_.animation("sprOldmanFace", 0),
                            resources_.animation("sprBartenderFace", 0), resources_.animation("sprSushiGuyFace", 0),
                            resources_.animation("sprCEOFace", 0),
                            resources_.animation("sprDennisStraightFace", 0), resources_.animation("sprJonatanStraightFace", 0),
                            resources_.animation("sprBrandonFace", 0), resources_.animation("sprWileyFace", 0)}};
  // The space of this font is one pixel wide, which runs the words together.
  room_.hudArt.description.glyphs.at(' ').advance = 4;
}

void WalkRoomBuilder::loadArt() {
  for (auto& stairs : room_.stairs) stairs.trigger = stairTrigger(stairs, room_.obstacles);
  closeHouse();
  if (room_.phoneRaid && room_.phoneRaid->office) {
    auto& office = *room_.phoneRaid->office;
    office.bagPosition = golfBag_.at(0).position;
    office.bag = std::move(golfBag_);
    std::tie(office.desk, office.deskBounds) = desk_;
    office.arrow.position = office.desk + glm::vec2(12, -20);
  }
  if (room_.body.empty() && (!room_.stairs.empty() || !room_.elevators.empty())) {
    // The second floor has no player instance. The player comes by the stairs or by the elevator.
    const auto& player = resources_.object(withBiker(room_.id) ? "objPlayerBiker" : "objPlayerMouse");
    if (!room_.hall) room_.spawn = room_.stairs.empty() ? room_.elevators.front().floor.position : room_.stairs.front().arrival;
    room_.body = resources_.animation(player.sprite, player.depth);
    room_.playerMask = resources_.sprite(player.mask).mask;
  }
  // objEnemy turns to the player in its Create event.
  for (auto& enemy : room_.enemies) {
    if (enemy.kind != EnemyKind::Unarmed) continue;
    const auto delta = room_.spawn - enemy.position;
    enemy.direction = glm::degrees(std::atan2(-delta.y, delta.x));
  }
  if (std::ranges::contains(room_.enemies, EnemyKind::Briefcase, &EnemySpawn::kind)) loadBriefcaseArt();
  auto& assets = room_.enemyAssets;
  if (!room_.enemies.empty()) {
    loadActors(enemyArt);
    assets.legs = resources_.animation("sprELegs", resources_.object("objEnemyMelee").depth);
    assets.bruteLegs = resources_.animation("sprEFatLegs", resources_.object("objEnemyFat").depth);
    assets.waiterLegs = resources_.animation("sprWaiterLegs", resources_.object("objWaiter").depth);
    assets.kneelingLegs = resources_.animation("sprEM16CourchingLegs", resources_.object("objEHideM16").depth);
    assets.drinkingLegs = resources_.animation("sprEDrinkingLegs", resources_.object("objEnemySitDrink").depth);
  }
  if (std::ranges::contains(room_.enemies, true, &EnemySpawn::police)) {
    loadActors(stationArt);
    // The pistols in his hands are no part of the chief.
    for (const auto pose : {EnemySprite::ChiefArm, EnemySprite::ChiefShoot}) {
      assets.actors[static_cast<usize>(pose)].mask = assets.art(EnemySprite::ChiefTalk).mask;
    }
    assets.policeLegs = resources_.animation("sprPoliceLegs", resources_.object("objPolice").depth);
    room_.policeBash = resources_.animation("sprPAttackBashPolice", resources_.object("objEnemyBash").depth);
    room_.policeDrill = resources_.animation("sprPDrillKillPolice", resources_.object("objPDrillKill").depth);
  }
  if (room_.raid) {
    loadActors(raidArt);
    const auto depth = resources_.object("objSwat").depth;
    room_.raid->legs = resources_.animation("sprSwatLegs", depth);
    room_.raid->stumble = resources_.animation("sprSwatStumble", depth);
  }
  if (room_.dumpster) {
    loadActors(hoboArt);
    assets.hoboLegs = resources_.animation("sprHoboLegs", resources_.object("objHobo").depth);
    assets.hoboBash = resources_.animation("sprPBashHobo", resources_.object("objPHoboBash").depth);
  }
  if (!room_.body.empty()) {
    loadPlayerArt();
    if (withBiker(room_.id)) loadRiderArt();
    loadEffectArt();
    loadHudArt();
  }
}

// objVictimWall hides two layers of tiles: the floor below him, and the blood until he is dead.
void hideTiles(WalkRoom& room) {
  if (!room.shop || room.shop->gang.empty()) return;
  constexpr i32 bloodDepth = 1001;
  constexpr i32 floorDepth = 1003;
  std::erase_if(room.scenery.draws, [&](SpriteDraw& draw) {
    if (draw.depth != bloodDepth && draw.depth != floorDepth) return false;
    const auto scene = draw.depth == bloodDepth ? Decoration::Scene::Murder : Decoration::Scene::ThreatOrMurder;
    room.decorations.push_back({.frames = {std::move(draw)}, .firstFrame = 0, .frameSpeed = 0, .scene = scene});
    return true;
  });
}

// The picture of the scenery ends at the edge of the room. Two parts of the sauna have walls below it, and the alley and
// three houses have a piece of floor above it or on its left side. At the fair a pillar and some fences stand on the edge.
void keepOuterScenery(WalkRoom& room, const AtlasIndex& atlas) {
  const glm::vec2 size{room.scenery.camera.width, room.scenery.camera.height};
  const auto reachesOut = [&](const SpriteDraw& draw) {
    // A tile is a part of its image and never crosses the edge.
    if (!atlas.contains(draw.texture) || atlas.image(draw.texture).size != glm::ivec2(draw.source.width, draw.source.height)) return false;
    const auto box = placedMask(opaqueBounds(atlas, draw), draw);
    return box.left < 0 || box.top < 0 || box.right > size.x || box.bottom > size.y;
  };
  std::erase_if(room.scenery.draws, [&](SpriteDraw& draw) {
    const auto& place = draw.position;
    if (place.x >= 0 && place.y >= 0 && place.x < size.x && place.y < size.y && !reachesOut(draw)) return false;
    room.decorations.push_back({.frames = {std::move(draw)}, .firstFrame = 0, .frameSpeed = 0});
    return true;
  });
}

// The van knocks down three pillars of the corridor behind the door.
void loosenPillars(WalkRoom& room) {
  if (!room.van) return;
  constexpr i32 pillarDepth = -99;
  constexpr std::array places{glm::vec2(320, 128), glm::vec2(384, 128), glm::vec2(320, 192)};
  std::erase_if(room.scenery.draws, [&](SpriteDraw& draw) {
    if (draw.depth != pillarDepth || !std::ranges::contains(places, draw.position)) return false;
    room.van->pillars.push_back(std::move(draw));
    return true;
  });
}

// It also runs over the windows.
void loosenGlass(WalkRoom& room, Resources& resources) {
  if (!room.van) return;
  const auto picture = [&](std::string_view sprite, std::string_view object) { return resources.animation(sprite, resources.object(object).depth).front(); };
  const auto flat = picture("sprGlassPanelDestroyedH", "objGlassPanelDestroyedH");
  const auto upright = picture("sprGlassPanelDestroyedV", "objGlassPanelDestroyedV");
  for (auto& panel : room.glass) {
    panel.crushed = panel.bounds.upright() ? upright : flat;
    panel.crushed->position = panel.intact.position;
  }
}

// A ladder brings the player to the place where he starts in this room.
void placeLadder(WalkRoom& room) {
  if (room.hatch && !room.hatch->down) room.hatch->arrival = room.spawn;
}

void buildNavigation(WalkRoom& room) {
  if (room.enemies.empty() && !room.dumpster && !room.hall && !room.phoneRaid) return;
  const auto& mask = room.hall || room.phoneRaid ? room.playerMask : room.enemyAssets.art(room.dumpster ? EnemySprite::HoboBat : EnemySprite::Club).mask;
  const auto clearance = std::max({std::abs(mask.left), std::abs(mask.right), std::abs(mask.top), std::abs(mask.bottom)});
  const auto& bounds = room.scenery.camera;
  if (room.train) {
    auto& train = *room.train;
    if (train.draw.texture.empty() || train.frames.size() != 13) {
      throw RuntimeError("Missing Metro train sprite or subway door frames");
    }
    train.openObstacles = room.obstacles;
    train.openNavigation = NavigationGrid(bounds.width, bounds.height, train.openObstacles, clearance);
    room.obstacles.push_back(train.bounds);
  }
  room.clearance = clearance;
  room.navigation = NavigationGrid(bounds.width, bounds.height, room.obstacles, clearance);
  if (room.exitBarriers.empty() || room.dumpster) return;
  auto closed = room.obstacles;
  std::ranges::transform(room.exitBarriers, std::back_inserter(closed), &ExitBarrier::bounds);
  // A wall is missing behind the stairs of the mafia club. Nobody gets there, so it is no way around the house.
  std::ranges::transform(room.stairs, std::back_inserter(closed), &Stairway::trigger);
  Street street{NavigationGrid(bounds.width, bounds.height, closed, clearance), {}};
  street.cells = street.grid.region(room.spawn);
  room.street = std::move(street);
}

}

WalkRoom loadWalkRoom(const std::filesystem::path& path) {
  @autoreleasepool {
    WalkRoom room;
    room.id = roomIdOf(path);
    room.file = path.stem().string();

    const RoomFile file(path);
    const auto& data = file.data();
    room.view = roomRect(*data.camera());
    Resources resources(path.parent_path().parent_path());
    WalkRoomBuilder builder(room, path, roomRect(*data.bounds()), resources);
    room.scenery = loadScene(data, path, SceneView::Room, resources,
                             [&](RoomInstance& instance) { return builder.place(instance); });
    builder.placeRailPosts(data);
    builder.loadArt();
    hideTiles(room);
    keepOuterScenery(room, AtlasIndex::of(path.parent_path().parent_path()));
    loosenPillars(room);
    loosenGlass(room, resources);
    placeLadder(room);
    buildNavigation(room);

    if (room.body.empty() || room.legs.empty()) {
      throw RuntimeError("The room has no supported player spawn and walking frames: {}", path.string());
    }
    if (room.view.width <= 0 || room.view.height <= 0) throw RuntimeError("Invalid walk camera: {}", path.string());
    return room;
  }
}

}
