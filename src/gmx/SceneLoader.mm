#include "SceneLoader.hpp"
#include "errors/RuntimeError.hpp"

#include "scene/RoomId.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ranges>

namespace oh::gmx {
namespace {

glm::vec2 point(const roomdata::Point& value) {
  if (!std::isfinite(value.x()) || !std::isfinite(value.y())) throw RuntimeError("Non-finite room position or scale");
  return {value.x(), value.y()};
}

glm::vec2 spriteOffset(std::string_view object) {
  // These door objects shift their placed position in their Create event.
  if (object == "objDoorH" || object == "objDoorH2" || object == "objCellDoor") return {0, 5};
  if (object == "objDoorV" || object == "objDoorV2" || object == "objLockedDoor") return {5, 0};
  return {0, 0};
}

void appendBackgrounds(std::vector<SpriteDraw>& draws, const roomdata::Room& room) {
  for (const auto* background : *room.backgrounds()) {
    const i32 depth = background->foreground() ? std::numeric_limits<i32>::min() : std::numeric_limits<i32>::max();
    draws.push_back({background->tileset()->string_view(), {}, point(*background->position()),
                     {}, {1, 1}, 0, 0xffffffff, depth});
  }
}

void appendTiles(std::vector<SpriteDraw>& draws, const roomdata::Room& room, const std::filesystem::path& roomPath) {
  for (const auto* layer : *room.tile_layers()) {
    const std::filesystem::path texture = layer->tileset()->string_view();
    for (const auto* tile : *layer->tiles()) {
      const auto source = roomRect(tile->source());
      if (source.x < 0 || source.y < 0 || source.width <= 0 || source.height <= 0) {
        throw RuntimeError("Invalid room tile rectangle: {}", roomPath.string());
      }
      draws.push_back({texture, source, point(tile->position()), {}, point(tile->scale()), 0, tile->color(), layer->depth()});
    }
  }
}

void appendInstance(std::vector<SpriteDraw>& draws, RoomInstance& instance, Resources& resources) {
  if (!instance.visible) return;
  auto& draw = instance.draw;
  const auto& placement = instance.placement;
  if (instance.name == "objShadowH" || instance.name == "objShadowV") {
    // Their Draw events subtract a gradient from the floor.
    draw.source = {0, 0, 16, 16};
    draw.color = placement.shadow_start();
    draw.subtract = true;
    draw.gradient = Gradient{placement.shadow_end(), instance.name == "objShadowH"};
  } else {
    if (instance.sprite.empty()) return;
    draw.subtract = instance.name == "objSecretSewerShadow" || instance.name == "objSewerShadow" || instance.name == "objSwatFade";
    if (instance.name == "objEnemyIdlePee") draw.rotation = placement.direction().value_or(draw.rotation);
    // The lamps of the arcade. Only the game changes their colors.
    if (instance.name.starts_with("objArcadeLight")) draw.additive = true;
    if (instance.name == "objSaunaSteam") {
      // Its Draw event adds it to the picture in a light gray, so the room below it stays visible.
      draw.additive = true;
      draw.color = 0xffc0c0c0;
    }
    const auto count = resources.sprite(instance.sprite).frames.size();
    resources.setSprite(draw, instance.sprite, static_cast<i32>(static_cast<usize>(instance.frame) % std::max<usize>(count, 1)));
    if (instance.shadow) {
      auto shade = draw;
      shade.position += *instance.shadow;
      shade.color = 0x80000000;
      draws.push_back(std::move(shade));
    }
  }
  draws.push_back(std::move(draw));
}

// Guests of the dream sit in the chairs and wear the masks of three animals.
void appendDreamMask(std::vector<SpriteDraw>& draws, i32 mask, SpriteDraw pose, Resources& resources) {
  resources.setSprite(pose, "sprMasks", mask);
  draws.push_back(std::move(pose));
}

// The open safe of the club throws its papers on the floor in its Create event.
void appendSafePapers(std::vector<SpriteDraw>& draws, SpriteDraw pose, Resources& resources) {
  const auto& papers = resources.object("objClubSafePapers");
  resources.setSprite(pose, papers.sprite, 0);
  pose.depth = papers.depth;
  draws.push_back(std::move(pose));
}

void appendInstances(std::vector<SpriteDraw>& draws, const roomdata::Room& room, Resources& resources,
                     const InstancePlacer& place) {
  // A fixed seed gives a room the same litter on every visit and in every capture.
  std::mt19937 random{0x726f6f6dU};
  const glm::vec2 size{room.bounds()->width(), room.bounds()->height()};
  for (const auto* placement : *room.objects()) {
    const auto name = placement->object()->string_view();
    // These objects draw interface elements at runtime.
    // The secret mask of the alley is Russell, who is exclusive to the console versions. A flag removes it in GMX.
    if ((name == "objSecretMask" && !placement->frame()) || name == "objMaskMenu" || name == "objEffector" || name == "objEffectorHouse" || name == "objEffectorHospital") continue;
    const auto& object = resources.object(name);
    SpriteDraw draw;
    draw.position = point(*placement->position()) + spriteOffset(name);
    draw.scale = point(*placement->scale());
    const auto look = createLook(name, draw.position / size, random);
    draw.rotation = placement->angle_override().value_or(look.rotation.value_or(placement->rotation() + look.turn));
    draw.scale *= look.scale;
    draw.color = look.color == 0xffffffff ? placement->color() : look.color;
    draw.depth = placement->depth().value_or(look.depth.value_or(object.depth));

    const auto* override = placement->sprite();
    const auto sprite = override ? override->string_view() : look.sprite.empty() ? std::string_view(object.sprite) : look.sprite;
    const auto mask = object.mask.empty() ? sprite : std::string_view(object.mask);
    const auto visible = placement->visible().value_or(object.visible);
    // A room frame override takes precedence over the object's Create event.
    const auto frame = placement->frame().value_or(look.frame);
    if (!std::isfinite(draw.rotation) || !std::isfinite(frame) || frame < 0 ||
        frame >= static_cast<f32>(std::numeric_limits<i32>::max()) ||
        (placement->direction() && !std::isfinite(*placement->direction()))) {
      throw RuntimeError("Invalid room placement for {}", name);
    }
    // Their parents draw the shadows of furniture and other solid things. Walls have none.
    const bool furniture = resources.inherits(name, "objFurniture") || (resources.inherits(name, "objSolid") && !resources.inherits(name, "objWall"));
    RoomInstance instance{name, object, *placement, std::move(draw), sprite, mask, visible,
                          frame, look.frameSpeed, shadowOffset(name, furniture), look.pause};
    if (place && place(instance)) continue;
    // The room is still whole, and the police have not come yet.
    if (name == "objExplosion" || name == "objSwatVan" || name == "objLaser") continue;
    const auto seat = instance.draw;
    appendInstance(draws, instance, resources);
    if (name == "objDreamPeople") appendDreamMask(draws, placement->mask(), seat, resources);
    if (name == "objClubSafe") appendSafePapers(draws, seat, resources);
  }
}

}

GmxScene loadScene(const roomdata::Room& room, const std::filesystem::path& roomPath, SceneView view,
                   Resources& resources, const InstancePlacer& place) {
  GmxScene result;
  result.camera = roomRect(view == SceneView::Camera ? *room.camera() : *room.bounds());
  if (result.camera.width <= 0 || result.camera.height <= 0) {
    throw RuntimeError("Invalid room camera dimensions: {}", roomPath.string());
  }
  result.clearColor = room.clear_color();
  appendBackgrounds(result.draws, room);
  appendTiles(result.draws, room, roomPath);
  appendInstances(result.draws, room, resources, place);
  std::ranges::stable_sort(result.draws, std::ranges::greater{}, &SpriteDraw::depth);
  return result;
}

}

namespace oh {

GmxScene loadGmxScene(const std::filesystem::path& roomPath, SceneView view) {
  @autoreleasepool {
    gmx::Resources resources(roomPath.parent_path().parent_path());
    const gmx::RoomFile room(roomPath);
    return gmx::loadScene(room.data(), roomPath, view, resources);
  }
}

ScanlineArt loadGmxScanlines(const std::filesystem::path& rooms) {
  @autoreleasepool {
    const gmx::RoomFile startup(roomPath(rooms, RoomId::Startup));
    gmx::Resources resources(rooms.parent_path());
    const auto& object = resources.object("objScanlines");
    return {gmx::roomRect(*startup.data().bounds()), resources.animation(object.sprite, object.depth).at(0)};
  }
}

}
