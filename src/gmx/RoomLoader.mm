#include "AtlasIndex.hpp"
#include "DecorationLoader.hpp"
#include "EffectArtLoader.hpp"
#include "EnemyLoader.hpp"
#include "ExitLoader.hpp"
#include "Furniture.hpp"
#include "HudArtLoader.hpp"
#include "PlayerArtLoader.hpp"
#include "RiderLoader.hpp"
#include "SceneArtLoader.hpp"
#include "SecretLoader.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/Room.hpp"
#include <glm/trigonometric.hpp>
#include <magic_enum/magic_enum.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <utility>

namespace oh {
namespace {

using namespace gmx;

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
    if (stretch > 10'000) throw RuntimeError("The stairs at {}, {} reach no wall", position.x, position.y);
    bounds = widened(probe);
  }
  return widened(position);
}

// Takes the gameplay instances out of the scenery and loads the art that they need.
class RoomBuilder {
public:
  RoomBuilder(Room& room, const std::filesystem::path& path, PixelRect bounds, Resources& resources)
      : room_(room), directory_(path.parent_path()), bounds_(bounds), resources_(resources) {}

  bool place(RoomInstance& instance);
  void placeCornerPosts(const roomdata::Room& room);
  void loadArt();
  // Scenes can take parts of the scenery for themselves.
  void hideTiles();
  void finishScenes();
  const std::optional<CollisionBox>& walker() const { return walker_; }

private:
  bool placePlayer(const RoomInstance& instance);
  bool placeBarrier(const RoomInstance& instance);
  bool placeScene(RoomInstance& instance);
  bool placeSolid(RoomInstance& instance);
  bool placeLight(const RoomInstance& instance);
  bool placeWeapon(const RoomInstance& instance);
  bool placeGlass(const RoomInstance& instance);
  bool placeAquarium(const RoomInstance& instance);

  void closeHouse();
  void loadBriefcaseArt();

  RoomDraft draft() { return {room_, resources_, AtlasIndex::of(directory_.parent_path()), directory_, static_cast<f32>(bounds_.width), walker_}; }
  CollisionBox maskBounds(const RoomInstance& instance) { return draft().maskBounds(instance); }

  Room& room_;
  std::filesystem::path directory_;
  PixelRect bounds_;
  Resources& resources_;
  std::vector<CollisionBox> rails_;
  std::vector<CollisionBox> walls_;
  std::optional<CollisionBox> walker_;
  std::vector<std::unique_ptr<SceneArtLoader>> scenes_ = sceneArtLoaders();
};

bool RoomBuilder::place(RoomInstance& instance) {
  if (instance.name == "objBackgroundColor") room_.gradient = true;
  if (instance.name == "objBackgroundColorClear") room_.gradient = room_.brightGradient = true;
  // The scenery of the scenes and everything that moves comes before the furniture, because some of it has a mask that stops nobody.
  const auto room = draft();
  // Their mask counts whether they are seen or not, and they are drawn as well.
  if (instance.name == "objShadowH" || instance.name == "objShadowV") room_.stairShadows.push_back(room.maskBounds(instance));
  const bool taken = placeExit(instance, room) || placePlayer(instance) || placeEnemy(instance, room) || placeBarrier(instance) || placeHiddenMask(instance, room) ||
                     placeShow(instance, room) || placeScene(instance) || placeRider(instance, room) || placeLight(instance) || placeWeapon(instance) ||
                     placeGlass(instance) || placeSolid(instance) || placeHiddenThing(instance, room) || placeAquarium(instance) || placeDecoration(instance, room);
  if (taken) resources_.addDepth(instance.draw.depth);
  return taken;
}

bool RoomBuilder::placeScene(RoomInstance& instance) {
  return std::ranges::any_of(scenes_, [&](const auto& scene) { return scene->place(instance, draft()); });
}

void RoomBuilder::hideTiles() {
  for (const auto& scene : scenes_) scene->takeTiles(draft());
}

void RoomBuilder::finishScenes() {
  for (const auto& scene : scenes_) {
    if (auto art = scene->finish(draft())) room_.scenes.push_back(std::move(art));
  }
}

bool RoomBuilder::placePlayer(const RoomInstance& instance) {
  if (instance.name != "objPlayerMouse" && instance.name != "objPlayerMouseHouse") return false;
  room_.spawn = instance.draw.position;
  room_.spawnInventory.briefcase = instance.sprite == "sprPWalkBag";
  const bool gown = instance.sprite == "sprPWalkHospital";
  room_.body = resources_.animation(room_.spawnInventory.briefcase || gown ? std::string_view(instance.object.sprite) : instance.sprite,
                                    instance.draw.depth);
  room_.playerMask = resources_.sprite(instance.mask).mask;
  return true;
}

bool RoomBuilder::placeBarrier(const RoomInstance& instance) {
  const bool sideways = instance.name == "objVertBarrier";
  if ((sideways || instance.name == "objHorBarrier") && instance.placement.exit_barrier()) {
    room_.exitBarriers.push_back({maskBounds(instance), instance.placement.exit_barrier(), sideways});
    return true;
  }
  return false;
}

bool RoomBuilder::placeSolid(RoomInstance& instance) {
  if (instance.mask.empty()) return false;
  const bool solid = instance.placement.solid().value_or(instance.object.solid) || becomesSolid(instance.name);
  const auto bounds = maskBounds(instance);
  const auto& mask = resources_.sprite(instance.mask);
  for (const auto& [part, turned] : solidParts(instance, mask)) {
    if (solid || instance.name.starts_with("objWall")) {
      room_.obstacles.push_back(part);
      if (turned) room_.turnedObstacles.push_back({part, *turned});
    }
    if (instance.name.starts_with("objWall")) walls_.push_back(part);
    if (solid && !resources_.inherits(instance.name, "objSolid")) room_.lowObstacles.push_back(part);
    if (instance.name.starts_with("objWallSoft")) room_.thinWalls.push_back(part);
    if (resources_.inherits(instance.name, "objFurniture")) room_.furniture.push_back(part);
  }

  if (isCar(instance.name)) draft().addCarBody(resources_.sprite(instance.mask).mask, instance.draw);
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

// The posts at the ends of the rails are only tiles in the source, and the player put his shoulder through them. So are the
// posts where a wall ends above or below another one that ends beside it: neither wall covers that corner, and the player
// and the enemies stood in it with a corner of their masks.
void RoomBuilder::placeCornerPosts(const roomdata::Room& room) {
  // The red post in the picture of the corners.
  constexpr PixelRect railPost{16, 0, 8, 8};
  constexpr i32 post = 8;
  for (const auto* layer : *room.tile_layers()) {
    if (layer->tileset()->string_view() != "tlCorners1") continue;
    for (const auto* tile : *layer->tiles()) {
      const auto source = roomRect(tile->source());
      if (source.width != post || source.height != post) continue;
      const glm::vec2 place(tile->position().x(), tile->position().y());
      const CollisionBox box{place.x, place.y, place.x + static_cast<f32>(post), place.y + static_cast<f32>(post)};
      const auto touches = [&](const CollisionBox& rail) {
        return rail.left <= box.right && rail.right >= box.left && rail.top <= box.bottom && rail.bottom >= box.top;
      };
      const auto beside = [&](const CollisionBox& wall) {
        return (wall.right == box.left || wall.left == box.right) && wall.top < box.bottom && wall.bottom > box.top;
      };
      const auto aboveOrBelow = [&](const CollisionBox& wall) {
        return (wall.bottom == box.top || wall.top == box.bottom) && wall.left < box.right && wall.right > box.left;
      };
      const auto covers = [&](const CollisionBox& solid) {
        return solid.left < box.right && solid.right > box.left && solid.top < box.bottom && solid.bottom > box.top;
      };
      const bool rail = source.x == railPost.x && source.y == railPost.y && std::ranges::any_of(rails_, touches);
      const bool corner = std::ranges::any_of(walls_, beside) && std::ranges::any_of(walls_, aboveOrBelow);
      if ((rail || corner) && std::ranges::none_of(room_.obstacles, covers)) room_.obstacles.push_back(box);
    }
  }
}

bool RoomBuilder::placeLight(const RoomInstance& instance) {
  if (instance.name != "objLight") return false;
  const auto* light = instance.placement.light();
  if (!light) throw RuntimeError("A light needs a color and a radius");
  const auto color = light->color();
  room_.lights.push_back({instance.draw.position, glm::vec3(color & 0xffU, color >> 8 & 0xffU, color >> 16 & 0xffU) / 255.0F, light->radius()});
  return true;
}

bool RoomBuilder::placeWeapon(const RoomInstance& instance) {
  if (instance.name == "objWeapon") {
    room_.randomWeapons.push_back({instance.draw.position, {}, instance.draw.depth});
    return true;
  }
  if (instance.name != "objSpecificWeapon") return false;
  if (const auto* choices = instance.placement.frame_choices()) {
    auto& place = room_.randomWeapons.emplace_back(instance.draw.position);
    place.depth = instance.draw.depth;
    for (const auto frame : *choices) {
      const auto kind = magic_enum::enum_cast<WeaponKind>(frame);
      if (!kind || *kind == WeaponKind::None) throw RuntimeError("Unsupported random weapon: {}", frame);
      place.kinds.push_back(*kind);
    }
    return true;
  }
  const auto kind = static_cast<WeaponKind>(instance.frame);
  constexpr std::array known{WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::Uzi, WeaponKind::SubmachineGun, WeaponKind::Bat, WeaponKind::Cue, WeaponKind::Crowbar, WeaponKind::Pan, WeaponKind::BoilingPot, WeaponKind::Pot, WeaponKind::Trophy};
  if (!std::ranges::contains(known, kind)) throw RuntimeError("Unsupported weapon on the floor: {}", instance.frame);
  room_.weapons.push_back({kind, instance.draw.position, 0, 0, static_cast<f32>(room_.weapons.size()) * 137, 1, 1,
                           magazine(kind), false, instance.draw.depth});
  return true;
}

bool RoomBuilder::placeAquarium(const RoomInstance& instance) {
  if (instance.name != "objAquarium") return false;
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

bool RoomBuilder::placeGlass(const RoomInstance& instance) {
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

// Nobody gets to a place where the player cannot follow him. Then the mission could not end.
void RoomBuilder::closeHouse() {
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

void RoomBuilder::loadBriefcaseArt() {
  const auto& object = resources_.object("objBriefcase");
  room_.briefcaseArt = BriefcaseArt{resources_.animation(object.sprite, object.depth).front(),
                                    resources_.animation("sprArrow", object.depth).front(),
                                    resources_.sprite(object.sprite).mask};
}

void RoomBuilder::loadArt() {
  for (auto& stairs : room_.stairs) stairs.trigger = stairTrigger(stairs, room_.obstacles);
  closeHouse();
  if (room_.body.empty() && (!room_.stairs.empty() || !room_.elevators.empty())) {
    // The second floor has no player instance. The player comes by the stairs or by the elevator.
    const auto& player = resources_.object(withBiker(room_.id) ? "objPlayerBiker" : "objPlayerMouse");
    if (room_.id != RoomId::MansionHall) room_.spawn = room_.stairs.empty() ? room_.elevators.front().floor.position : room_.stairs.front().arrival;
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
  loadEnemyArt(draft());
  if (!room_.body.empty()) {
    loadPlayerArt(draft());
    if (withBiker(room_.id)) loadRiderArt(draft());
    loadEffectArt(draft());
    loadHudArt(draft());
  }
}

// The picture of the scenery ends at the edge of the room. Two parts of the sauna have walls below it, and the alley and
// three houses have a piece of floor above it or on its left side. At the fair a pillar and some fences stand on the edge.
void keepOuterScenery(Room& room, const AtlasIndex& atlas) {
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

void buildNavigation(Room& room, const std::optional<CollisionBox>& walker) {
  if (room.enemies.empty() && !walker) return;
  const auto& mask = walker ? *walker : room.enemyAssets.art(EnemySprite::Club).mask;
  const auto clearance = std::max({std::abs(mask.left), std::abs(mask.right), std::abs(mask.top), std::abs(mask.bottom)});
  const auto& bounds = room.scenery.camera;
  room.clearance = clearance;
  room.navigation = NavigationGrid(bounds.width, bounds.height, room.obstacles, clearance);
  if (room.exitBarriers.empty() || room.id == RoomId::Alley) return;
  auto closed = room.obstacles;
  std::ranges::transform(room.exitBarriers, std::back_inserter(closed), &ExitBarrier::bounds);
  // A wall is missing behind the stairs of the mafia club. Nobody gets there, so it is no way around the house.
  std::ranges::transform(room.stairs, std::back_inserter(closed), &Stairway::trigger);
  Street street{NavigationGrid(bounds.width, bounds.height, closed, clearance), {}};
  street.cells = street.grid.region(room.spawn);
  room.street = std::move(street);
}

}

Room loadRoom(const std::filesystem::path& path) {
  @autoreleasepool {
    Room room;
    room.id = roomIdOf(path);
    room.file = path.stem().string();

    const RoomFile file(path);
    const auto& data = file.data();
    room.view = roomRect(*data.camera());
    Resources resources(path.parent_path().parent_path());
    RoomBuilder builder(room, path, roomRect(*data.bounds()), resources);
    room.scenery = loadScene(data, path, SceneView::Room, resources,
                             [&](RoomInstance& instance) { return builder.place(instance); });
    builder.placeCornerPosts(data);
    builder.loadArt();
    builder.hideTiles();
    keepOuterScenery(room, AtlasIndex::of(path.parent_path().parent_path()));
    builder.finishScenes();
    for (const auto& decoration : room.decorations) resources.addDepth(decoration.frames.front().depth);
    resources.addDepth(WeaponDrop{}.depth); // A thrown weapon that lies still.
    room.depths = resources.depths();
    room.rebuildCollisions();
    buildNavigation(room, builder.walker());

    if (room.body.empty() || room.legs.empty()) {
      throw RuntimeError("The room has no supported player spawn and walking frames: {}", path.string());
    }
    if (room.view.width <= 0 || room.view.height <= 0) throw RuntimeError("Invalid walk camera: {}", path.string());
    return room;
  }
}

}
