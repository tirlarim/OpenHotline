#include "Fonts.hpp"
#include "SceneLoader.hpp"

#include "scene/Chapter.hpp"
#include "scene/Palette.hpp"
#include "scene/WalkRoom.hpp"

#include <glm/trigonometric.hpp>

#import <AppKit/NSBitmapImageRep.h>
#import <AppKit/NSColor.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>

namespace openhotline {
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
    ActorArt{EnemySprite::SearchRifle, "objEnemy", "sprESearchM16", false},
    ActorArt{EnemySprite::SearchShotgun, "objEnemy", "sprESearchShotgun", false},
    ActorArt{EnemySprite::SearchDoubleBarrel, "objEnemy", "sprESearchDoubleBarrel", false},
    ActorArt{EnemySprite::Sit, "objEnemySit", "sprEnemySit", false},
    ActorArt{EnemySprite::Rise, "objEnemySit", "sprEnemyRise", false},
    ActorArt{EnemySprite::BackRifle, "objDeadBody", "sprEBackMachinegun", false},
    ActorArt{EnemySprite::FrontRifle, "objDeadBody", "sprEFrontMachinegun", false},
};

constexpr std::array hoboArt{
    ActorArt{EnemySprite::HoboBat, "objHobo", "sprHoboWalkBat", true},
    ActorArt{EnemySprite::HoboUnarmed, "objHobo", "sprHoboWalk", true},
    ActorArt{EnemySprite::HoboAttack, "objHobo", "sprHoboAttack", true},
    ActorArt{EnemySprite::HoboKnockedOut, "objHoboKnockedOut", "sprHoboGetUp", false},
    ActorArt{EnemySprite::HoboBashed, "objDeadBody", "sprHoboBashed", false},
    ActorArt{EnemySprite::HoboGround, "objDeadBody", "sprHoboGround", false},
};

std::optional<EnemyKind> enemyKind(std::string_view name, std::string_view sprite) {
  // Other sprites of objEnemy carry guns.
  if (name == "objEnemy") return sprite == "sprEWalkUnarmed" ? EnemyKind::Unarmed : EnemyKind::Gunman;
  if (name == "objEnemyPatrol") return EnemyKind::Guard;
  if (name == "objEnemySit") return EnemyKind::Sitting;
  if (name == "objEnemyIdlePee") return EnemyKind::Pee;
  if (name == "objEnemyIdleSmoke") return EnemyKind::Smoke;
  if (name == "objEnemyMelee") return EnemyKind::Mobile;
  if (name == "objEnemyMeleeStationary") return EnemyKind::Stationary;
  if (name == "objESubwayStatic") return EnemyKind::Briefcase;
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
CollisionBox opaqueBounds(const SpriteDraw& frame) {
  auto* bitmap = [[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:@(frame.texture.c_str())]];
  if (!bitmap) throw RuntimeError("Could not read weapon collision bounds: {}", frame.texture.string());
  NSInteger left = bitmap.pixelsWide, top = bitmap.pixelsHigh, right = 0, bottom = 0;
  for (NSInteger y = 0; y < bitmap.pixelsHigh; ++y) {
    for (NSInteger x = 0; x < bitmap.pixelsWide; ++x) {
      if ([bitmap colorAtX:x y:y].alphaComponent == 0) continue;
      left = std::min(left, x);
      top = std::min(top, y);
      right = std::max(right, x + 1);
      bottom = std::max(bottom, y + 1);
    }
  }
  return {static_cast<f32>(left) - frame.origin.x, static_cast<f32>(top) - frame.origin.y,
          static_cast<f32>(right) - frame.origin.x, static_cast<f32>(bottom) - frame.origin.y};
}

// Takes the gameplay instances out of the scenery and loads the art that they need.
class WalkRoomBuilder {
public:
  WalkRoomBuilder(WalkRoom& room, const std::filesystem::path& path, PixelRect bounds, Resources& resources)
      : room_(room), directory_(path.parent_path()), bounds_(bounds), resources_(resources) {}

  bool place(RoomInstance& instance);
  void loadArt();

private:
  bool placeTransition(RoomInstance& instance);
  bool placePlayer(const RoomInstance& instance);
  bool placeEnemy(const RoomInstance& instance);
  bool placeSubway(RoomInstance& instance);
  bool placeAlley(const RoomInstance& instance);
  bool placeCar(const RoomInstance& instance);
  bool placeSolid(RoomInstance& instance);
  bool placeStory(const RoomInstance& instance);
  void placeHome(const RoomInstance& instance);
  void placeShop(const RoomInstance& instance);
  bool placeWeapon(const RoomInstance& instance);
  bool placeGlass(const RoomInstance& instance);
  bool placeDecoration(const RoomInstance& instance);

  void loadActors(std::span<const ActorArt> actors);
  void loadBriefcaseArt();
  void loadPlayerArt();
  void loadEffectArt();
  void loadHudArt();

  CollisionBox maskBounds(const RoomInstance& instance) {
    return placedMask(resources_.sprite(instance.mask).mask, instance.draw);
  }

  WalkRoom& room_;
  std::filesystem::path directory_;
  PixelRect bounds_;
  Resources& resources_;
};

bool WalkRoomBuilder::place(RoomInstance& instance) {
  return placeTransition(instance) || placePlayer(instance) || placeEnemy(instance) || placeSubway(instance) ||
         placeAlley(instance) || placeCar(instance) || placeStory(instance) || placeWeapon(instance) ||
         placeGlass(instance) || placeSolid(instance) || placeDecoration(instance);
}

bool WalkRoomBuilder::placeTransition(RoomInstance& instance) {
  if (instance.name == "objBackgroundColor") room_.gradient = true;
  if (instance.name != "objTransitioner") return false;
  // The stairs between two floors, by the room that has them.
  struct Passage {
    RoomId room;
    RoomId destination;
    glm::vec2 direction;
    std::string_view next;
    i32 arrow;
  };
  static constexpr std::array passages{
      Passage{RoomId::StationEntrance, RoomId::StationDownstairs, {0, -1}, "room_next(room)", 1},
      Passage{RoomId::StationDownstairs, RoomId::StationEntrance, {0, 1}, "room_previous(room)", 3},
      Passage{RoomId::Apartment, RoomId::ApartmentHall, {-1, 0}, "room_next(room)", 2},
      Passage{RoomId::ApartmentHall, RoomId::Apartment, {1, 0}, "room_previous(room)", 0},
      Passage{RoomId::SecondHome, RoomId::SecondHomeHall, {-1, 0}, "room_next(room)", 2},
      Passage{RoomId::SecondHomeHall, RoomId::SecondHome, {1, 0}, "room_previous(room)", 0},
      Passage{RoomId::BuildingEntrance, RoomId::BuildingFloor, {1, 0}, "room_next(room)", 0},
      Passage{RoomId::BuildingFloor, RoomId::BuildingEntrance, {-1, 0}, "room_previous(room)", 2}};
  const auto* const passage = std::ranges::find(passages, room_.id, &Passage::room);
  if (passage == passages.end()) return true;

  // Parse the literal assignments on one side of the mask widening loop.
  const auto nextRoom = instance.code.find("nextroom=");
  if (nextRoom == std::string_view::npos) throw RuntimeError("These stairs have no GMX destination");
  const auto settings = creationAssignments(instance.code.substr(std::min(nextRoom, instance.code.find("addx="))));
  if (scalar(settings, "addx", 0) != passage->direction.x || scalar(settings, "addy", 0) != passage->direction.y ||
      assigned(settings, "nextroom") != passage->next) {
    throw RuntimeError("Unexpected GMX stair direction or destination");
  }
  const auto arrival = instance.draw.position - passage->direction * 22.0F;
  resources_.setSprite(instance.draw, "sprGoArrow", passage->arrow);
  room_.stairs = Stairway{roomPath(directory_, passage->destination), arrival, passage->direction,
                          resources_.sprite(instance.mask).mask, instance.draw,
                          resources_.animation("sprArrowGray", instance.draw.depth)};
  for (auto& frame : room_.stairs->usedArrow) {
    frame.position = instance.draw.position;
    frame.rotation = passage->direction.x != 0 ? passage->direction.x * 90 : passage->direction.y > 0 ? 0 : 180;
  }
  return true;
}

bool WalkRoomBuilder::placePlayer(const RoomInstance& instance) {
  if (instance.name != "objPlayerMouse" && instance.name != "objPlayerMouseHouse") return false;
  room_.spawn = instance.draw.position;
  room_.spawnInventory.briefcase = instance.sprite == "sprPWalkBag";
  room_.body = resources_.animation(room_.spawnInventory.briefcase ? std::string_view(instance.object.sprite) : instance.sprite,
                                    instance.draw.depth);
  room_.playerMask = resources_.sprite(instance.mask).mask;
  return true;
}

bool WalkRoomBuilder::placeEnemy(const RoomInstance& instance) {
  const auto kind = enemyKind(instance.name, instance.sprite);
  if (!kind || !instance.visible) return false;
  const auto direction = scalar(instance.values, "direction", std::numeric_limits<f32>::quiet_NaN());
  room_.enemies.push_back({*kind, instance.draw.position,
                           std::isfinite(direction) ? std::optional(direction) : std::nullopt});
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
    train.doors.push_back({draw.position, literal(assigned(instance.values, "on"), -1) == 0});
    if (train.frames.empty()) train.frames = resources_.animation(instance.sprite, draw.depth);
    return true;
  }
  return false;
}

bool WalkRoomBuilder::placeAlley(const RoomInstance& instance) {
  if (room_.id != RoomId::Alley && room_.id != RoomId::BuildingEntrance) return false;
  const auto& draw = instance.draw;
  if (instance.name == "objHorBarrier" && scalar(instance.values, "ylimit", 0) > 0) {
    room_.exitBarriers.push_back(maskBounds(instance));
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
  std::filesystem::path destination;
  if (room_.id == RoomId::StationEntrance) destination = roomPath(directory_, RoomId::Alley);
  else if (room_.id == RoomId::Alley || room_.id == RoomId::BuildingEntrance) destination = roomPath(directory_, RoomId::Score);
  // The shop is the last room of a chapter, so its car only drives away.
  else if (inShop(room_.id)) destination = roomPath(directory_, RoomId::Apartment);
  else if (inHomeHall(room_.id)) destination = roomPath(directory_, chapterInfo(chapterOf(room_.id)).mission);
  const auto radians = glm::radians(draw.rotation);
  const glm::vec2 boardingDirection{std::round(std::sin(radians)), std::round(std::cos(radians))};
  room_.car = Car{std::move(bottom), std::move(frames), placedMask(resources_.sprite(instance.sprite).mask, draw),
                  std::move(destination), boardingDirection};
  room_.obstacles.push_back(maskBounds(instance));
  room_.lowObstacles.push_back(maskBounds(instance));
  return true;
}

bool WalkRoomBuilder::placeSolid(RoomInstance& instance) {
  if (!defined(instance.mask)) return false;
  const bool solid = literal(assigned(instance.values, "solid"), static_cast<i32>(instance.object.solid)) != 0;
  const auto bounds = maskBounds(instance);
  if (solid || instance.name.starts_with("objWall")) room_.obstacles.push_back(bounds);
  if (solid && !resources_.inherits(instance.name, "objSolid")) room_.lowObstacles.push_back(bounds);
  if (resources_.inherits(instance.name, "objFurniture")) room_.furniture.push_back(bounds);

  const bool horizontal = instance.name == "objDoorH";
  if ((!horizontal && instance.name != "objDoorV") || !defined(instance.sprite)) return false;
  resources_.setSprite(instance.draw, instance.sprite, literal(assigned(instance.values, "image_index"), 0));
  room_.doors.push_back({instance.draw, bounds, resources_.sprite(instance.mask).mask, horizontal, solid, instance.visible});
  return true;
}

bool WalkRoomBuilder::placeStory(const RoomInstance& instance) {
  if (instance.name == "objLight") {
    const auto name = assigned(instance.values, "color");
    const auto color = name == "c_yellow" ? gm::yellow : name == "c_aqua" ? gm::aqua : gm::red;
    room_.lights.push_back({instance.draw.position, color, scalar(instance.values, "radius", 96)});
    return true;
  }
  if (inShop(room_.id) && (instance.name == "objNicklasStore" || instance.name == "objSixpack" ||
                           instance.name == "objNicklasPizza" || instance.name == "objPizzaTake")) {
    placeShop(instance);
    return true;
  }
  if (atHome(room_.id) && (instance.name == "objAnsweringMachine" || instance.name == "objBox" || instance.name == "objPlayerForm")) {
    placeHome(instance);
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
  const bool pizza = room_.id == RoomId::PizzaShop;
  if (instance.name == "objSixpack" || instance.name == "objPizzaTake") {
    // Both gifts turn by a random angle. A fixed one looks the same on every visit.
    shop.gift = draw;
    shop.gift.rotation = 20;
    resources_.setSprite(shop.gift, instance.sprite, 0);
    shop.giftBounds = maskBounds(instance);
    shop.giftSide = pizza ? glm::vec2(0, 1) : glm::vec2(1, 0);
    return;
  }
  shop.clerk = resources_.animation(instance.sprite, draw.depth);
  for (auto& frame : shop.clerk) frame.position = draw.position;
  shop.clerkSpeed = pizza ? 0.1F : 0.15F;
  shop.front = pizza ? 1 : -1;
  // He looks for the player 32 pixels in front of himself, on the other side of the counter.
  shop.counter = maskBounds(instance);
  shop.counter.top += 32 * shop.front;
  shop.counter.bottom += 32 * shop.front;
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
  home.arrow = resources_.animation("sprArrow", draw.depth);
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
  // objBox and objPlayerForm turn by a random angle. A fixed one looks the same on every visit.
  constexpr f32 angle = 20;
  if (instance.name == "objPlayerForm") {
    home.form = placed(instance.sprite, draw.depth, angle).front();
    home.formBounds = placedMask(resources_.sprite(instance.sprite).mask, *home.form);
    return;
  }
  home.box = placed("sprBox", draw.depth, angle).front();
  home.openBox = placed("sprBoxOpen", draw.depth, angle);
  home.boxBounds = placedMask(resources_.sprite("sprBox").mask, home.box);
}

bool WalkRoomBuilder::placeWeapon(const RoomInstance& instance) {
  if (instance.name == "objWeapon") {
    room_.randomWeapons.push_back(instance.draw.position);
    return true;
  }
  if (instance.name != "objSpecificWeapon") return false;
  const auto kind = static_cast<WeaponKind>(instance.frame);
  if (kind != WeaponKind::Shotgun && kind != WeaponKind::Bat) throw RuntimeError("Unsupported weapon on the floor: {}", instance.frame);
  room_.weapons.push_back({kind, instance.draw.position, 0, 0, static_cast<f32>(room_.weapons.size()) * 137, 1, 1,
                           magazine(kind)});
  return true;
}

bool WalkRoomBuilder::placeGlass(const RoomInstance& instance) {
  if (instance.name != "objGlassPanelH") return false;
  GlassPanel panel{.intact = instance.draw, .broken = instance.draw, .bounds = maskBounds(instance)};
  resources_.setSprite(panel.intact, instance.sprite, 0);
  resources_.setSprite(panel.broken, "sprGlassPanelBrokenH", 0);
  room_.obstacles.push_back(panel.bounds);
  room_.glass.push_back(std::move(panel));
  return true;
}

bool WalkRoomBuilder::placeDecoration(const RoomInstance& instance) {
  if (instance.name == "objToken") {
    auto frames = resources_.animation(instance.sprite, instance.draw.depth);
    for (auto& frame : frames) frame.position = instance.draw.position;
    const auto letter = literal(assigned(instance.values, "letter"), 0);
    if (letter < 0 || static_cast<usize>(letter) >= letterCount) throw RuntimeError("Unknown hidden letter: {}", letter);
    room_.token = HiddenToken{static_cast<usize>(letter), std::move(frames),
                              placedMask(resources_.sprite(instance.sprite).mask, instance.draw)};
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
    room_.aquarium = Aquarium{placed(instance.sprite, instance.draw.depth, 0xffffffff),
                              placed("sprAquariumBreak", resources_.object("objAquariumBreak").depth, 0xffffffff),
                              placed("sprAquariumWater", resources_.object("objAquariumWater").depth, 0x80ffffff), maskBounds(instance)};
    return true;
  }
  if (!instance.visible || instance.frameSpeed == 0) return false;
  const auto& draw = instance.draw;
  auto frames = resources_.animation(instance.sprite, draw.depth);
  for (auto& frame : frames) {
    frame.position = draw.position;
    frame.rotation = draw.rotation;
    frame.scale = draw.scale;
    frame.color = draw.color;
  }
  if (frames.empty()) return false;
  room_.decorations.push_back({std::move(frames), instance.frame, instance.frameSpeed, instance.shadow, instance.pause});
  if (instance.name == "objPizzaDisplay") {
    auto glass = room_.decorations.back().frames.front();
    resources_.setSprite(glass, "sprPizzaGlass", 0);
    glass.color = 0x80ffffff;
    room_.decorations.push_back({{std::move(glass)}, 0, 0.2F, std::nullopt});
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

void WalkRoomBuilder::loadActors(std::span<const ActorArt> actors) {
  for (const auto& actor : actors) {
    const auto& object = resources_.object(actor.object);
    const auto& mask = resources_.sprite(defined(object.mask) ? std::string_view(object.mask) : actor.sprite).mask;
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
  // The weapons in the order of their frames.
  constexpr std::array<std::string_view, weaponSlots - 1> weapons{"M16", "Shotgun", "Club", "Pipe", "Bat", "Knife", "DoubleBarrel"};
  for (usize index = 0; index < weapons.size(); ++index) {
    assets.weaponHitMasks[index + 1] = opaqueBounds(assets.weapons.at(index));
  }

  const auto deadDepth = resources_.object("objPlayerDead").depth;
  room_.deathFrames = {resources_.animation("sprPBackBlunt", deadDepth), resources_.animation("sprPFrontBlunt", deadDepth),
                       resources_.animation("sprPBackCut", deadDepth), resources_.animation("sprPBackShotgun", deadDepth),
                       resources_.animation("sprPBackMachinegun", deadDepth)};

  const auto depth = room_.body.front().depth;
  room_.legs = resources_.animation("sprLegs", depth);
  room_.masks = resources_.animation("sprMasks", depth);
  room_.maskSlip = resources_.animation("sprPMaskSlip", depth);
  room_.maskSlipCovers = {resources_.animation("sprRoosterMask", depth), resources_.animation("sprOwlMask", depth),
                          resources_.animation("sprTigerMask", depth)};
  room_.bagWalk = resources_.animation("sprPWalkBag", depth);
  room_.bagAttack = resources_.animation("sprPAttackBag", depth);
  room_.bagExecution = resources_.animation("sprPBagKill", resources_.object("objPBluntKill").depth);
  room_.attacks[0] = resources_.animation("sprPAttackPunch", depth);
  room_.executions[0] = resources_.animation("sprPAttackBash", resources_.object("objEnemyBash").depth);
  room_.bullet = resources_.animation("sprBullet", resources_.object("objBullet").depth);
  const auto shieldDepth = resources_.object("objPlayerShieldMouse").depth;
  room_.shieldArt = {resources_.animation("sprPHumanShieldDoubleBarrel", shieldDepth), resources_.animation("sprPHumanShieldDoubleBarrelShoot1", shieldDepth),
                     resources_.animation("sprPHumanShieldDoubleBarrelShoot2", shieldDepth), resources_.animation("sprShieldSnapDoubleBarrel", shieldDepth)};
  room_.throat = resources_.animation("sprPAttackThroat", resources_.object("objPAttackThroat").depth);
  room_.snap = resources_.animation("sprPAttackSnap", resources_.object("objPAttackSnap").depth);
  room_.secondBarrel = resources_.animation("sprPAttackDoubleBarrel2", depth);
  for (usize index = 0; index < weapons.size(); ++index) {
    const auto name = weapons[index];
    const auto* const execution = name == "Knife" ? "objPKnifeKill" : "objPBluntKill";
    room_.armedWalks[index + 1] = resources_.animation(fmt::format("sprPWalk{}", name), depth);
    room_.attacks[index + 1] = resources_.animation(fmt::format("sprPAttack{}{}", name, name == "DoubleBarrel" ? "1" : ""), depth);
    if (!isGun(static_cast<WeaponKind>(index))) room_.executions[index + 1] = resources_.animation(fmt::format("sprP{}Kill", name), resources_.object(execution).depth);
  }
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
  load(EffectSprite::Shard, "sprShards", "objShard");
  load(EffectSprite::Impact, "sprHit", "objHit");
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
                            resources_.animation("sprNicklasPizzaFace", 0)}};
  // The space of this font is one pixel wide, which runs the words together.
  room_.hudArt.description.glyphs.at(' ').advance = 4;
}

void WalkRoomBuilder::loadArt() {
  if (room_.stairs) {
    auto& stairs = *room_.stairs;
    stairs.trigger = stairTrigger(stairs, room_.obstacles);
    if (room_.body.empty()) {
      // The lower floor has no player instance. The player walks in from the stairs.
      const auto& player = resources_.object("objPlayerMouse");
      room_.spawn = stairs.arrival;
      room_.body = resources_.animation(player.sprite, player.depth);
      room_.playerMask = resources_.sprite(player.mask).mask;
    }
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
  }
  if (room_.dumpster) {
    loadActors(hoboArt);
    assets.hoboLegs = resources_.animation("sprHoboLegs", resources_.object("objHobo").depth);
    assets.hoboBash = resources_.animation("sprPBashHobo", resources_.object("objPHoboBash").depth);
  }
  if (!room_.body.empty()) {
    loadPlayerArt();
    loadEffectArt();
    loadHudArt();
  }
}

void buildNavigation(WalkRoom& room) {
  if (room.enemies.empty() && !room.dumpster) return;
  const auto& mask = room.enemyAssets.art(room.dumpster ? EnemySprite::HoboBat : EnemySprite::Club).mask;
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
}

}

WalkRoom loadWalkRoom(const std::filesystem::path& path) {
  @autoreleasepool {
    WalkRoom room;
    room.id = roomIdOf(path);
    room.title = room.id == RoomId::Other ? path.stem().stem().string() : std::string(roomTitle(room.id));

    auto* xml = readXML(path, @"room");
    room.view = camera(xml, SceneView::Camera);
    room.persistent = number<i32>(field(xml, @"persistent")) != 0;
    Resources resources(path.parent_path().parent_path());
    WalkRoomBuilder builder(room, path, camera(xml, SceneView::Room), resources);
    room.scenery = loadScene(xml, path, SceneView::Room, resources,
                             [&](RoomInstance& instance) { return builder.place(instance); });
    builder.loadArt();
    buildNavigation(room);

    if (room.body.empty() || room.legs.empty()) {
      throw RuntimeError("The room has no supported player spawn and walking frames: {}", path.string());
    }
    if (room.view.width <= 0 || room.view.height <= 0) throw RuntimeError("Invalid walk camera: {}", path.string());
    return room;
  }
}

}
