#include "SceneLoader.hpp"

#include <algorithm>
#include <limits>
#include <ranges>

namespace openhotline::gmx {
namespace {

u32 shadowColor(std::string_view value) {
  if (value == "c_gray") return 0xff808080;
  if (value == "c_ltgray") return 0xffc0c0c0;
  if (value == "c_dkgray") return 0xff404040;
  return 0xff000000;
}

glm::vec2 spriteOffset(std::string_view object) {
  // These door objects shift their placed position in their Create event.
  if (object == "objDoorH") return {0, 5};
  if (object == "objDoorV") return {5, 0};
  return {0, 0};
}

void appendBackgrounds(std::vector<SpriteDraw>& draws, NSXMLElement* room, Resources& resources) {
  auto* list = [[room elementsForName:@"backgrounds"] firstObject];
  for (NSXMLElement* item in [list elementsForName:@"background"]) {
    if (!number<i32>(attribute(item, @"visible"))) continue;
    const auto name = text(attribute(item, @"name"));
    if (!defined(name)) continue;
    if (number<i32>(attribute(item, @"htiled")) || number<i32>(attribute(item, @"vtiled")) ||
        number<i32>(attribute(item, @"stretch"))) {
      throw RuntimeError("M1 requires an unscaled, untiled GMX background: {}", name);
    }
    const i32 depth = number<i32>(attribute(item, @"foreground")) ?
        std::numeric_limits<i32>::min() : std::numeric_limits<i32>::max();
    draws.push_back({resources.background(name), {}, position(item), {}, {1, 1}, 0, 0xffffffff, depth});
  }
}

void appendTiles(std::vector<SpriteDraw>& draws, NSXMLElement* room, const std::filesystem::path& roomPath,
                 Resources& resources) {
  auto* list = [[room elementsForName:@"tiles"] firstObject];
  for (NSXMLElement* item in [list elementsForName:@"tile"]) {
    const auto name = text(attribute(item, @"bgName"));
    if (!defined(name)) continue;
    const PixelRect source{number<i32>(attribute(item, @"xo")), number<i32>(attribute(item, @"yo")),
                           number<i32>(attribute(item, @"w")), number<i32>(attribute(item, @"h"))};
    if (source.x < 0 || source.y < 0 || source.width <= 0 || source.height <= 0) {
      throw RuntimeError("Invalid GMX tile rectangle: {}", roomPath.string());
    }
    draws.push_back({resources.background(name), source, position(item), {}, scale(item), 0,
                     color(attribute(item, @"colour")), number<i32>(attribute(item, @"depth"))});
  }
}

void appendInstance(std::vector<SpriteDraw>& draws, RoomInstance& instance, Resources& resources) {
  if (!instance.visible) return;
  auto& draw = instance.draw;
  const auto& values = instance.values;
  if (instance.name == "objShadowH" || instance.name == "objShadowV") {
    // Their Draw events subtract a gradient from the floor.
    draw.source = {0, 0, 16, 16};
    draw.color = shadowColor(assigned(values, "color1"));
    draw.subtract = true;
    draw.gradient = Gradient{shadowColor(assigned(values, "color2")), instance.name == "objShadowH"};
  } else {
    if (!defined(instance.sprite)) return;
    if (instance.name == "objEnemyIdlePee") draw.rotation = scalar(values, "direction", draw.rotation);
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
void appendDreamMask(std::vector<SpriteDraw>& draws, const Assignments& values, SpriteDraw pose, Resources& resources) {
  resources.setSprite(pose, "sprMasks", literal(assigned(values, "maskindex"), 0));
  draws.push_back(std::move(pose));
}

void appendInstances(std::vector<SpriteDraw>& draws, NSXMLElement* room, Resources& resources,
                     const InstancePlacer& place) {
  auto* list = [[room elementsForName:@"instances"] firstObject];
  // A fixed seed gives a room the same litter on every visit and in every capture.
  std::mt19937 random{0x726f6f6dU};
  const glm::vec2 size{number<f32>(field(room, @"width")), number<f32>(field(room, @"height"))};
  for (NSXMLElement* item in [list elementsForName:@"instance"]) {
    const auto name = text(attribute(item, @"objName"));
    // These objects draw interface elements at runtime.
    // The secret mask of the alley is Russell, who is exclusive to the console versions. A flag removes it in GMX.
    if (name == "objSecretMask" || name == "objMaskMenu" || name == "objEffector" || name == "objEffectorHouse") continue;
    const auto& object = resources.object(name);
    const auto code = text(attribute(item, @"code"));
    const auto values = creationAssignments(code);

    SpriteDraw draw;
    draw.position = position(item) + spriteOffset(name);
    draw.scale = scale(item);
    draw.scale = {scalar(values, "image_xscale", draw.scale.x), scalar(values, "image_yscale", draw.scale.y)};
    const auto look = createLook(name, draw.position / size, random);
    draw.rotation = scalar(values, "image_angle", look.rotation.value_or(middleOfRandom(values, "image_angle").value_or(number<f32>(attribute(item, @"rotation")))));
    draw.color = color(attribute(item, @"colour"));
    draw.depth = literal(assigned(values, "depth"), object.depth);

    const auto override = assigned(values, "sprite_index");
    const auto sprite = identifier(override) ? override : look.sprite.empty() ? std::string_view(object.sprite) : look.sprite;
    const auto mask = defined(object.mask) ? std::string_view(object.mask) : sprite;
    const bool visible = literal(assigned(values, "visible"), static_cast<i32>(object.visible)) != 0;
    // Creation code runs after the Create event, so its frame wins.
    const auto frame = literal(assigned(values, "image_index"), look.frame);
    RoomInstance instance{name, object, code, values, std::move(draw), sprite, mask, visible,
                          frame, look.frameSpeed, shadowOffset(name), look.pause};
    if (place && place(instance)) continue;
    const auto seat = instance.draw;
    appendInstance(draws, instance, resources);
    if (name == "objDreamPeople") appendDreamMask(draws, values, seat, resources);
  }
}

}

GmxScene loadScene(NSXMLElement* room, const std::filesystem::path& roomPath, SceneView view,
                   Resources& resources, const InstancePlacer& place) {
  GmxScene result;
  result.camera = camera(room, view);
  if (result.camera.width <= 0 || result.camera.height <= 0) {
    throw RuntimeError("Invalid GMX camera dimensions: {}", roomPath.string());
  }
  if (number<i32>(field(room, @"showcolour"))) {
    result.clearColor = color(field(room, @"colour")) | 0xff000000;
  }
  appendBackgrounds(result.draws, room, resources);
  appendTiles(result.draws, room, roomPath, resources);
  appendInstances(result.draws, room, resources, place);
  std::ranges::stable_sort(result.draws, std::ranges::greater{}, &SpriteDraw::depth);
  return result;
}

}

namespace openhotline {

GmxScene loadGmxScene(const std::filesystem::path& roomPath, SceneView view) {
  @autoreleasepool {
    gmx::Resources resources(roomPath.parent_path().parent_path());
    return gmx::loadScene(gmx::readXML(roomPath, @"room"), roomPath, view, resources);
  }
}

ScanlineArt loadGmxScanlines(const std::filesystem::path& rooms) {
  @autoreleasepool {
    auto* startup = gmx::readXML(gmx::resourcePath(rooms, "rmEnableSteam", ".room.gmx"), @"room");
    gmx::Resources resources(rooms.parent_path());
    const auto& object = resources.object("objScanlines");
    return {gmx::camera(startup, SceneView::Room), resources.animation(object.sprite, object.depth).at(0)};
  }
}

}
