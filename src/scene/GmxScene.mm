#include "GmxScene.hpp"
#include "Results.hpp"
#include "WalkRoom.hpp"

#include <glm/trigonometric.hpp>

#import <Foundation/Foundation.h>
#import <AppKit/NSBitmapImageRep.h>
#import <AppKit/NSColor.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <map>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace openhotline {
namespace {

NSString* attribute(NSXMLElement* element, NSString* key) {
  return [element attributeForName:key].stringValue;
}

NSString* field(NSXMLElement* element, NSString* key) {
  return [[element elementsForName:key] firstObject].stringValue;
}

std::string text(NSString* value) {
  auto* trimmed = [value stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
  return trimmed ? std::string(trimmed.UTF8String) : std::string{};
}

template<typename T>
T number(NSString* value, T fallback = {}) {
  if (!value) return fallback;
  const auto characters = text(value);
  T result{};
  const auto [end, error] = std::from_chars(characters.data(), characters.data() + characters.size(), result);
  if (error != std::errc{} || end != characters.data() + characters.size()) {
    throw std::runtime_error("Invalid GMX number: " + std::string(characters));
  }
  if constexpr (std::is_floating_point_v<T>) {
    if (!std::isfinite(result)) throw std::runtime_error("Non-finite GMX number");
  }
  return result;
}

std::uint32_t color(NSString* value) {
  const auto packed = number<std::int64_t>(value, 0xffffffff);
  if (packed < std::numeric_limits<std::int32_t>::min() || packed > std::numeric_limits<std::uint32_t>::max()) {
    throw std::runtime_error("Invalid GMX color");
  }
  return static_cast<std::uint32_t>(packed);
}

std::filesystem::path localPath(std::string_view value) {
  std::string normalized(value);
  std::ranges::replace(normalized, '\\', '/');
  const std::filesystem::path path(normalized);
  if (path.empty() || path.is_absolute() || normalized.find(':') != std::string::npos ||
      std::ranges::any_of(path, [](const auto& part) { return part == ".."; })) {
    throw std::runtime_error("Invalid relative GMX resource path: " + normalized);
  }
  return path;
}

std::filesystem::path resourcePath(const std::filesystem::path& directory, std::string_view name, const char* suffix) {
  const auto relative = localPath(name);
  if (relative.has_parent_path() || relative == ".") {
    throw std::runtime_error("Invalid GMX resource name: " + std::string(name));
  }
  return directory / (std::string(name) + suffix);
}

NSXMLElement* readXML(const std::filesystem::path& path, NSString* name) {
  NSURL* url = [NSURL fileURLWithPath:@(path.c_str())];
  NSError* error = nil;
  auto* document = [[NSXMLDocument alloc] initWithContentsOfURL:url
      options:NSXMLNodeLoadExternalEntitiesNever error:&error];
  if (![document.rootElement.name isEqualToString:name]) {
    const auto* detail = error ? error.localizedDescription.UTF8String : "unexpected XML root element";
    throw std::runtime_error(path.string() + ": " + detail);
  }
  return document.rootElement;
}

PixelRect camera(NSXMLElement* room, SceneView mode) {
  if (mode == SceneView::Camera && number<int>(field(room, @"enableViews"))) {
    auto* views = [[room elementsForName:@"views"] firstObject];
    for (NSXMLElement* view in [views elementsForName:@"view"]) {
      if (!number<int>(attribute(view, @"visible"))) continue;
      return {number<int>(attribute(view, @"xview")), number<int>(attribute(view, @"yview")),
              number<int>(attribute(view, @"wview")), number<int>(attribute(view, @"hview"))};
    }
  }
  return {0, 0, number<int>(field(room, @"width")), number<int>(field(room, @"height"))};
}

std::filesystem::path backgroundTexture(const std::filesystem::path& directory, std::string_view name) {
  const auto path = resourcePath(directory, name, ".background.gmx");
  auto* xml = readXML(path, @"background");
  return directory / localPath(text(field(xml, @"data")));
}

struct StaticObject {
  std::string sprite;
  std::string mask;
  std::string parent;
  int depth = 0;
  bool visible = true;
  bool solid = false;
};

StaticObject readObject(const std::filesystem::path& root, std::string_view objectName) {
  auto* object = readXML(resourcePath(root / "objects", objectName, ".object.gmx"), @"object");
  return {text(field(object, @"spriteName")), text(field(object, @"maskName")), text(field(object, @"parentName")),
          number<int>(field(object, @"depth")), number<int>(field(object, @"visible"), 1) != 0,
          number<int>(field(object, @"solid")) != 0};
}

struct StaticSprite {
  std::map<int, std::filesystem::path> frames;
  PixelRect source;
  glm::vec2 origin;
  CollisionBox mask;
};

StaticSprite readSprite(const std::filesystem::path& directory, std::string_view name) {
  auto* sprite = readXML(resourcePath(directory, name, ".sprite.gmx"), @"sprite");
  StaticSprite result;
  result.source = {0, 0, number<int>(field(sprite, @"width")), number<int>(field(sprite, @"height"))};
  auto* originY = field(sprite, @"yorigin");
  if (!originY) originY = field(sprite, @"yorig");
  result.origin = {number<float>(field(sprite, @"xorig")), number<float>(originY)};
  if (result.source.width <= 0 || result.source.height <= 0) {
    throw std::runtime_error("Invalid GMX sprite dimensions: " + std::string(name));
  }
  result.mask = {
      number<float>(field(sprite, @"bbox_left")) - result.origin.x,
      number<float>(field(sprite, @"bbox_top")) - result.origin.y,
      number<float>(field(sprite, @"bbox_right"), static_cast<float>(result.source.width - 1)) + 1 - result.origin.x,
      number<float>(field(sprite, @"bbox_bottom"), static_cast<float>(result.source.height - 1)) + 1 - result.origin.y
  };

  auto* frames = [[sprite elementsForName:@"frames"] firstObject];
  for (NSXMLElement* frame in [frames elementsForName:@"frame"]) {
    result.frames.emplace(number<int>(attribute(frame, @"index")), directory / localPath(text(frame.stringValue)));
  }
  return result;
}

glm::vec2 position(NSXMLElement* element) {
  return {number<float>(attribute(element, @"x")), number<float>(attribute(element, @"y"))};
}

glm::vec2 scale(NSXMLElement* element) {
  return {number<float>(attribute(element, @"scaleX"), 1), number<float>(attribute(element, @"scaleY"), 1)};
}

std::string_view trim(std::string_view value) {
  constexpr std::string_view whitespace = " \t\r\n";
  const auto first = value.find_first_not_of(whitespace);
  if (first == value.npos) return {};
  return value.substr(first, value.find_last_not_of(whitespace) - first + 1);
}

bool identifier(std::string_view value) {
  constexpr std::string_view letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_";
  constexpr std::string_view digits = "0123456789";
  return !value.empty() && letters.find(value.front()) != value.npos &&
         std::ranges::all_of(value, [&](char c) {
           return letters.find(c) != value.npos || digits.find(c) != value.npos;
         });
}

using Assignments = std::map<std::string_view, std::string_view, std::less<>>;

Assignments creationAssignments(std::string_view code) {
  Assignments values;
  // Read leading assignments for the static preview. Stop when the code needs a GML runtime.
  for (auto line : code | std::views::split('\n')) {
    auto statement = trim(std::string_view(line.begin(), line.end()));
    statement = trim(statement.substr(0, statement.find("//")));
    if (statement.ends_with(';')) statement = trim(statement.substr(0, statement.size() - 1));
    if (statement.empty()) continue;
    const auto equal = statement.find('=');
    const auto key = trim(statement.substr(0, equal));
    if (equal == statement.npos || !identifier(key) || statement.find_first_of(";{}") != statement.npos) break;
    values[key] = trim(statement.substr(equal + 1));
  }
  return values;
}

std::string_view assigned(const Assignments& values, std::string_view key) {
  const auto found = values.find(key);
  return found == values.end() ? std::string_view{} : found->second;
}

template<typename T>
T literal(std::string_view value, T fallback) {
  if (value.empty()) return fallback;
  T result{};
  const auto end = value.data() + value.size();
  const auto parsed = std::from_chars(value.data(), end, result);
  if (parsed.ec != std::errc{} || parsed.ptr != end) return fallback;
  if constexpr (std::is_floating_point_v<T>) {
    if (!std::isfinite(result)) return fallback;
  }
  return result;
}

float scalar(const Assignments& values, std::string_view key, float fallback) {
  const auto value = assigned(values, key);
  const auto slash = value.find('/');
  if (slash == value.npos) return literal(value, fallback);
  const auto divisor = literal(trim(value.substr(slash + 1)), 0.0F);
  if (divisor == 0) return fallback;
  const auto quotient = literal(trim(value.substr(0, slash)), fallback * divisor) / divisor;
  return std::isfinite(quotient) ? quotient : fallback;
}

std::uint32_t shadowColor(std::string_view value) {
  if (value == "c_gray") return 0xff808080;
  if (value == "c_ltgray") return 0xffc0c0c0;
  return 0xff000000;
}

glm::vec2 spriteOffset(std::string_view object) {
  // These door objects shift their placed position in their Create event.
  if (object == "objDoorH") return {0, 5};
  if (object == "objDoorV") return {5, 0};
  return {0, 0};
}

bool defined(std::string_view name) {
  return !name.empty() && name != "<undefined>";
}

CollisionBox placedMask(CollisionBox mask, const SpriteDraw& draw) {
  return enclosingBox(collisionShape(mask, draw.position, draw.rotation, draw.scale));
}

std::vector<SpriteDraw> animation(const StaticSprite& sprite, int depth) {
  std::vector<SpriteDraw> frames;
  for (const auto& [index, texture] : sprite.frames) {
    frames.push_back({texture, sprite.source, {}, sprite.origin, {1, 1}, 0, 0xffffffff, depth});
  }
  return frames;
}

std::optional<EnemyKind> enemyKind(std::string_view name) {
  if (name == "objEnemyIdlePee") return EnemyKind::Pee;
  if (name == "objEnemyIdleSmoke") return EnemyKind::Smoke;
  if (name == "objEnemyMelee") return EnemyKind::Mobile;
  if (name == "objEnemyMeleeStationary") return EnemyKind::Stationary;
  if (name == "objESubwayStatic") return EnemyKind::Briefcase;
  return std::nullopt;
}

// Both Metro transitions widen sprMask by 0.25 per iteration until its probe at x+1 hits a solid.
CollisionBox stairTrigger(glm::vec2 position, CollisionBox mask, std::span<const CollisionBox> obstacles) {
  const auto probe = position + glm::vec2(1, 0);
  float scaleX = 1;
  auto bounds = enclosingBox(collisionShape(mask, probe));
  const auto overlapsProbe = [&](const CollisionBox& box) {
    return bounds.left < box.right && bounds.right > box.left &&
           bounds.top < box.bottom && bounds.bottom > box.top;
  };
  const bool hasWall = std::ranges::any_of(obstacles, [&](auto box) {
    return box.left >= probe.x && box.top < bounds.bottom && box.bottom > bounds.top;
  });
  if (hasWall) {
    while (std::ranges::none_of(obstacles, overlapsProbe)) {
      scaleX += 0.25F;
      bounds = enclosingBox(collisionShape(mask, probe, 0, {scaleX, 1}));
    }
  }
  return enclosingBox(collisionShape(mask, position, 0, {scaleX, 1}));
}

GmxScene loadScene(const std::filesystem::path& roomPath, SceneView view, WalkRoom* walk) {
  @autoreleasepool {
    auto* room = readXML(roomPath, @"room");
    const auto root = roomPath.parent_path().parent_path();
    GmxScene result;
    result.camera = camera(room, view);
    if (walk) {
      walk->view = camera(room, SceneView::Camera);
      walk->persistent = number<int>(field(room, @"persistent")) != 0;
    }
    if (result.camera.width <= 0 || result.camera.height <= 0) {
      throw std::runtime_error("Invalid GMX camera dimensions: " + roomPath.string());
    }
    if (number<int>(field(room, @"showcolour"))) {
      result.clearColor = color(field(room, @"colour")) | 0xff000000;
    }

    std::map<std::string, std::filesystem::path, std::less<>> backgrounds;
    const auto getBackground = [&](std::string_view name) {
      const auto found = backgrounds.find(name);
      if (found != backgrounds.end()) return found->second;
      return backgrounds.emplace(name, backgroundTexture(root / "background", name)).first->second;
    };

    auto* backgroundList = [[room elementsForName:@"backgrounds"] firstObject];
    for (NSXMLElement* item in [backgroundList elementsForName:@"background"]) {
      if (!number<int>(attribute(item, @"visible"))) continue;
      const auto name = text(attribute(item, @"name"));
      if (name.empty() || name == "<undefined>") continue;
      if (number<int>(attribute(item, @"htiled")) || number<int>(attribute(item, @"vtiled")) ||
          number<int>(attribute(item, @"stretch"))) {
        throw std::runtime_error("M1 requires an unscaled, untiled GMX background: " + std::string(name));
      }
      const int depth = number<int>(attribute(item, @"foreground")) ?
          std::numeric_limits<int>::min() : std::numeric_limits<int>::max();
      result.draws.push_back({getBackground(name), {}, position(item), {}, {1, 1}, 0, 0xffffffff, depth});
    }

    auto* tiles = [[room elementsForName:@"tiles"] firstObject];
    for (NSXMLElement* item in [tiles elementsForName:@"tile"]) {
      const auto name = text(attribute(item, @"bgName"));
      if (name.empty() || name == "<undefined>") continue;
      const PixelRect source{number<int>(attribute(item, @"xo")), number<int>(attribute(item, @"yo")),
                             number<int>(attribute(item, @"w")), number<int>(attribute(item, @"h"))};
      if (source.x < 0 || source.y < 0 || source.width <= 0 || source.height <= 0) {
        throw std::runtime_error("Invalid GMX tile rectangle: " + roomPath.string());
      }
      result.draws.push_back({getBackground(name), source, position(item), {},
                              scale(item), 0, color(attribute(item, @"colour")),
                              number<int>(attribute(item, @"depth"))});
    }

    std::map<std::string, StaticObject, std::less<>> objects;
    std::map<std::string, StaticSprite, std::less<>> sprites;
    const auto getObject = [&](std::string_view name) -> const StaticObject& {
      auto found = objects.find(name);
      if (found == objects.end()) found = objects.emplace(name, readObject(root, name)).first;
      return found->second;
    };
    const auto isFurniture = [&](std::string_view name) {
      while (defined(name)) {
        if (name == "objFurniture") return true;
        name = getObject(name).parent;
      }
      return false;
    };
    const auto getSprite = [&](std::string_view name) -> const StaticSprite& {
      auto found = sprites.find(name);
      if (found == sprites.end()) found = sprites.emplace(name, readSprite(root / "sprites", name)).first;
      return found->second;
    };
    const auto setSprite = [&](SpriteDraw& draw, std::string_view name, int index) {
      const auto& sprite = getSprite(name);
      const auto frame = sprite.frames.find(index);
      if (frame == sprite.frames.end()) {
        throw std::runtime_error("GMX sprite " + std::string(name) + " has no frame " + std::to_string(index));
      }
      draw.texture = frame->second;
      draw.source = sprite.source;
      draw.origin = sprite.origin;
    };

    auto* instances = [[room elementsForName:@"instances"] firstObject];
    for (NSXMLElement* item in [instances elementsForName:@"instance"]) {
      const auto name = text(attribute(item, @"objName"));
      // These objects draw interface elements at runtime.
      if (name == "objMaskMenu" || name == "objEffector" || name == "objEffectorHouse") continue;
      const auto& object = getObject(name);
      const auto code = text(attribute(item, @"code"));
      const auto values = creationAssignments(code);

      SpriteDraw draw;
      draw.position = position(item) + spriteOffset(name);
      draw.scale = scale(item);
      draw.scale = {scalar(values, "image_xscale", draw.scale.x), scalar(values, "image_yscale", draw.scale.y)};
      draw.rotation = scalar(values, "image_angle", number<float>(attribute(item, @"rotation")));
      draw.color = color(attribute(item, @"colour"));
      draw.depth = literal(assigned(values, "depth"), object.depth);

      const auto override = assigned(values, "sprite_index");
      const std::string_view spriteName = identifier(override) ? override : std::string_view(object.sprite);
      const bool visible = literal(assigned(values, "visible"), static_cast<int>(object.visible)) != 0;
      if (walk) {
        const std::string_view mask = defined(object.mask) ? std::string_view(object.mask) : spriteName;
        if (name == "objTransitioner") {
          const auto file = roomPath.filename();
          const bool entrance = file == "rmTrainstationEntrance.room.gmx";
          if (entrance || file == "rmTrainstationDownstairs.room.gmx") {
            // Parse the literal assignments after the mask widening loop.
            const auto nextRoom = code.find("nextroom=");
            if (nextRoom == std::string::npos) throw std::runtime_error("Metro stairs have no GMX destination");
            const auto settings = creationAssignments(std::string_view(code).substr(nextRoom));
            const auto vertical = scalar(settings, "addy", 0);
            if (vertical != (entrance ? -1 : 1) ||
                assigned(settings, "nextroom") != (entrance ? "room_next(room)" : "room_previous(room)")) {
              throw std::runtime_error("Unexpected GMX Metro stair direction or destination");
            }
            const auto destination = entrance ? "rmTrainstationDownstairs.room.gmx" : "rmTrainstationEntrance.room.gmx";
            const glm::vec2 direction{0, vertical};
            const auto arrival = draw.position - direction * 22.0F;
            setSprite(draw, "sprGoArrow", entrance ? 1 : 3);
            walk->stairs = Stairway{roomPath.parent_path() / destination, arrival, direction, getSprite(mask).mask, draw};
          }
          continue;
        }
        if (name == "objPlayerMouse") {
          walk->spawn = draw.position;
          walk->spawnInventory.briefcase = spriteName == "sprPWalkBag";
          walk->body = animation(getSprite(walk->spawnInventory.briefcase ? object.sprite : spriteName), draw.depth);
          walk->playerMask = getSprite(mask).mask;
          continue;
        }
        if (const auto kind = enemyKind(name); kind && visible) {
          const auto direction = scalar(values, "direction", std::numeric_limits<float>::quiet_NaN());
          walk->enemies.push_back({*kind, draw.position,
              std::isfinite(direction) ? std::optional(direction) : std::nullopt});
          continue;
        }
        if (roomPath.filename() == "rmTrainstationEntrance.room.gmx") {
          if (name == "objTrain" && draw.position.x < static_cast<float>(result.camera.width) * 0.5F) {
            // The left train is hidden on first entry and needs a separate collision state during the wave.
            setSprite(draw, spriteName, 0);
            if (!walk->train) walk->train.emplace();
            walk->train->draw = draw;
            walk->train->bounds = placedMask(getSprite(mask).mask, draw);
            continue;
          }
          if (name == "objSubwayDoor") {
            if (!walk->train) walk->train.emplace();
            walk->train->doors.push_back({draw.position, literal(assigned(values, "on"), -1) == 0});
            if (walk->train->frames.empty()) walk->train->frames = animation(getSprite(spriteName), draw.depth);
            continue;
          }
          // The right train remains hidden. GMX leaves its body solid.
          if (name == "objTrain") {
            walk->obstacles.push_back(placedMask(getSprite(mask).mask, draw));
            continue;
          }
        }
        if (name == "objDumpster" && roomPath.filename() == "rmAlley.room.gmx") {
          auto frames = animation(getSprite(spriteName), draw.depth);
          for (auto& frame : frames) frame.position = draw.position;
          const auto bounds = placedMask(getSprite(mask).mask, draw);
          auto arrow = animation(getSprite("sprArrow"), draw.depth).front();
          arrow.position = draw.position + glm::vec2(32, 60);
          arrow.rotation = 180;
          auto deposit = animation(getSprite("sprPLeaveBag"), getObject("objPlayerMouse").depth);
          if (frames.size() != 4 || deposit.size() != 6) throw std::runtime_error("Missing GMX dumpster or deposit frames");
          walk->dumpster = Dumpster{std::move(frames), bounds, std::move(arrow), std::move(deposit)};
          walk->obstacles.push_back(bounds);
          continue;
        }
        if (name == "objHorBarrier" && roomPath.filename() == "rmAlley.room.gmx" &&
            scalar(values, "ylimit", 0) > 0) {
          walk->alleyExitBarriers.push_back(placedMask(getSprite(mask).mask, draw));
          continue;
        }
        if (name == "objPlayerCarEnter") {
          if (walk->car) throw std::runtime_error("The Metro walk-through supports one car per room");
          const auto& bottomObject = getObject("objCarBottom");
          auto bottom = draw;
          bottom.depth = bottomObject.depth;
          setSprite(bottom, bottomObject.sprite, 0);
          const auto& sprite = getSprite(spriteName);
          auto frames = animation(sprite, draw.depth);
          if (frames.size() != 13) throw std::runtime_error("Missing GMX car frames");
          for (auto& frame : frames) {
            frame.position = draw.position;
            frame.rotation = draw.rotation;
            frame.scale = draw.scale;
            frame.color = draw.color;
          }
          const auto bounds = placedMask(getSprite(mask).mask, draw);
          std::filesystem::path destination;
          if (roomPath.filename() == "rmTrainstationEntrance.room.gmx") {
            destination = roomPath.parent_path() / "rmAlley.room.gmx";
          } else if (roomPath.filename() == "rmAlley.room.gmx") {
            destination = roomPath.parent_path() / "rmScore.room.gmx";
          }
          const auto radians = glm::radians(draw.rotation);
          const glm::vec2 boardingDirection{std::round(std::sin(radians)), std::round(std::cos(radians))};
          walk->car = Car{std::move(bottom), std::move(frames), placedMask(sprite.mask, draw),
                          std::move(destination), boardingDirection};
          walk->obstacles.push_back(bounds);
          continue;
        }
        const bool solid = literal(assigned(values, "solid"), static_cast<int>(object.solid)) != 0;
        if (defined(mask)) {
          const auto bounds = getSprite(mask).mask;
          if (solid || std::string_view(name).starts_with("objWall")) {
            walk->obstacles.push_back(placedMask(bounds, draw));
          }
          if (isFurniture(name)) walk->furniture.push_back(placedMask(bounds, draw));
          if ((name == "objDoorH" || name == "objDoorV") && defined(spriteName)) {
            setSprite(draw, spriteName, literal(assigned(values, "image_index"), 0));
            walk->doors.push_back({std::move(draw), bounds, name == "objDoorH", solid, visible});
            continue;
          }
        }
      }
      if (!visible) continue;

      if (name == "objShadowH" || name == "objShadowV") {
        // Their Draw events subtract a gradient from the floor.
        draw.source = {0, 0, 16, 16};
        draw.color = shadowColor(assigned(values, "color1"));
        draw.shadow = ShadowGradient{shadowColor(assigned(values, "color2")), name == "objShadowH"};
        result.draws.push_back(std::move(draw));
        continue;
      }

      if (!defined(spriteName)) continue;
      if (name == "objEnemyIdlePee") draw.rotation = scalar(values, "direction", draw.rotation);
      setSprite(draw, spriteName, literal(assigned(values, "image_index"), 0));
      result.draws.push_back(std::move(draw));
    }

    if (walk) {
      if (walk->stairs) {
        auto& stairs = *walk->stairs;
        stairs.trigger = stairTrigger(stairs.arrow.position, stairs.trigger, walk->obstacles);
      }
      if (walk->body.empty() && walk->stairs) {
        const auto player = readObject(root, "objPlayerMouse");
        walk->spawn = walk->stairs->arrival;
        walk->body = animation(getSprite(player.sprite), player.depth);
        walk->playerMask = getSprite(player.mask).mask;
      }
      if (!walk->body.empty()) walk->legs = animation(getSprite("sprLegs"), walk->body.front().depth);
      if (std::ranges::any_of(walk->enemies, [](const EnemySpawn& spawn) { return spawn.kind == EnemyKind::Briefcase; })) {
        const auto& object = getObject("objBriefcase");
        const auto& sprite = getSprite(object.sprite);
        walk->briefcaseArt = BriefcaseArt{animation(sprite, object.depth).front(),
                                         animation(getSprite("sprArrow"), object.depth).front(),
                                         sprite.mask};
      }
      auto& assets = walk->enemyAssets;
      const auto loadArt = [&](EnemySprite kind, std::string_view objectName, std::string_view spriteName, bool legs) {
        const auto& object = getObject(objectName);
        const auto& sprite = getSprite(spriteName);
        const auto mask = defined(object.mask) ? getSprite(object.mask).mask : sprite.mask;
        assets.actors[static_cast<std::size_t>(kind)] = {animation(sprite, object.depth), mask, legs};
      };
      if (!walk->enemies.empty()) {
        loadArt(EnemySprite::Pee, "objEnemyIdlePee", "sprEIdlePee", false);
        loadArt(EnemySprite::Smoke, "objEnemyIdleSmoke", "sprEIdleSmoke", false);
        loadArt(EnemySprite::Club, "objEnemyMelee", "sprEWalkClub", true);
        loadArt(EnemySprite::Pipe, "objEnemyMelee", "sprEWalkPipe", true);
        loadArt(EnemySprite::Bat, "objEnemyMelee", "sprEWalkBat", true);
        loadArt(EnemySprite::Knife, "objEnemyMelee", "sprEWalkKnife", true);
        loadArt(EnemySprite::Briefcase, "objESubwayStatic", "sprESubwayBriefcase", true);
        loadArt(EnemySprite::Unarmed, "objEnemy", "sprEWalkUnarmed", true);
        loadArt(EnemySprite::KnockedOut, "objKnockedOut", "sprEGetUp", false);
        loadArt(EnemySprite::AttackClub, "objEnemyMelee", "sprEAttackClub", true);
        loadArt(EnemySprite::AttackPipe, "objEnemyMelee", "sprEAttackPipe", true);
        loadArt(EnemySprite::AttackBat, "objEnemyMelee", "sprEAttackBat", true);
        loadArt(EnemySprite::AttackKnife, "objEnemyMelee", "sprEAttackKnife", true);
        loadArt(EnemySprite::SearchClub, "objEnemyMelee", "sprESearchClub", false);
        loadArt(EnemySprite::SearchPipe, "objEnemyMelee", "sprESearchPipe", false);
        loadArt(EnemySprite::SearchBat, "objEnemyMelee", "sprESearchBat", false);
        loadArt(EnemySprite::SearchKnife, "objEnemyMelee", "sprESearchKnife", false);
        loadArt(EnemySprite::BackBlunt, "objDeadBody", "sprEBackBlunt", false);
        loadArt(EnemySprite::FrontBlunt, "objDeadBody", "sprEFrontBlunt", false);
        loadArt(EnemySprite::BackCut, "objDeadBody", "sprEBackCut", false);
        loadArt(EnemySprite::BackBashed, "objDeadBody", "sprEBackBashed", false);
        loadArt(EnemySprite::BluntKill, "objDeadBody", "sprEBluntKill", false);
        loadArt(EnemySprite::FrontSlit, "objDeadBody", "sprEFrontSlit", false);
        loadArt(EnemySprite::SubwayDead, "objDeadBody", "sprESubwayDead", false);
        assets.legs = animation(getSprite("sprELegs"), getObject("objEnemyMelee").depth);
      }
      if (walk->dumpster) {
        loadArt(EnemySprite::HoboBat, "objHobo", "sprHoboWalkBat", true);
        loadArt(EnemySprite::HoboUnarmed, "objHobo", "sprHoboWalk", true);
        loadArt(EnemySprite::HoboAttack, "objHobo", "sprHoboAttack", true);
        loadArt(EnemySprite::HoboKnockedOut, "objHoboKnockedOut", "sprHoboGetUp", false);
        loadArt(EnemySprite::HoboBashed, "objDeadBody", "sprHoboBashed", false);
        loadArt(EnemySprite::HoboGround, "objDeadBody", "sprHoboGround", false);
        assets.hoboLegs = animation(getSprite("sprHoboLegs"), getObject("objHobo").depth);
        assets.hoboBash = animation(getSprite("sprPBashHobo"), getObject("objPHoboBash").depth);
      }
      if (!walk->body.empty()) {
        assets.weapons = animation(getSprite("sprWeapons"), getObject("objWeaponThrow").depth);
        assets.weaponMask = getSprite("sprWeaponMask").mask;
        const auto depth = getObject("objPlayerDead").depth;
        walk->deathFrames = {animation(getSprite("sprPBackBlunt"), depth),
                             animation(getSprite("sprPFrontBlunt"), depth),
                             animation(getSprite("sprPBackCut"), depth)};

        // GMX sprWeapons uses a separate collision mask for each frame.
        for (const auto weapon : {WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife}) {
          const auto& frame = assets.weapons[static_cast<std::size_t>(weapon)];
          auto* bitmap = [[NSBitmapImageRep alloc] initWithData:[NSData dataWithContentsOfFile:@(frame.texture.c_str())]];
          if (!bitmap) throw std::runtime_error("Could not read weapon collision bounds");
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
          assets.weaponHitMasks[weaponSlot(weapon)] = {
            static_cast<float>(left) - frame.origin.x, static_cast<float>(top) - frame.origin.y,
            static_cast<float>(right) - frame.origin.x, static_cast<float>(bottom) - frame.origin.y};
        }
        const auto playerDepth = walk->body.front().depth;
        walk->bagWalk = animation(getSprite("sprPWalkBag"), playerDepth);
        walk->bagAttack = animation(getSprite("sprPAttackBag"), playerDepth);
        walk->bagExecution = animation(getSprite("sprPBagKill"), getObject("objPBluntKill").depth);
        const std::array names{"Club", "Pipe", "Bat", "Knife"};
        walk->attacks[0] = animation(getSprite("sprPAttackPunch"), playerDepth);
        walk->executions[0] = animation(getSprite("sprPAttackBash"), getObject("objEnemyBash").depth);
        for (std::size_t index = 0; index < names.size(); ++index) {
          const auto name = std::string(names[index]);
          walk->armedWalks[index + 1] = animation(getSprite("sprPWalk" + name), playerDepth);
          walk->attacks[index + 1] = animation(getSprite("sprPAttack" + name), playerDepth);
          walk->executions[index + 1] = animation(getSprite("sprP" + name + "Kill"),
              getObject(name == "Knife" ? "objPKnifeKill" : "objPBluntKill").depth);
        }
      }
    }
    std::ranges::stable_sort(result.draws, std::ranges::greater{}, &SpriteDraw::depth);
    return result;
  }
}

}

GmxScene loadGmxScene(const std::filesystem::path& roomPath, SceneView view) {
  return loadScene(roomPath, view, nullptr);
}

GmxScene loadResultsScene(const std::filesystem::path& path, const MissionResults& summary) {
  @autoreleasepool {
    auto scene = loadGmxScene(path);
    const auto root = path.parent_path().parent_path();
    const auto width = static_cast<float>(scene.camera.width);
    const auto height = static_cast<float>(scene.camera.height);
    scene.clearColor = 0xff2b55ed;
    const auto shade = [&](int top, int bottom, std::uint32_t start, std::uint32_t end) {
      scene.draws.push_back({{}, {0, 0, scene.camera.width, bottom - top},
                             {0, static_cast<float>(top)}, {}, {1, 1}, 0, start, 0, ShadowGradient{end, false}});
    };
    // objScoreStats uses a shaded band between two black borders, with palms in silhouette.
    shade(40, scene.camera.height - 40, 0xff2b4ed5, 0xff000000);
    const auto palms = animation(readSprite(root / "sprites", "sprPalmTrees"), 0);
    for (std::size_t index = 0; index < 5; ++index) {
      auto palm = palms[index % palms.size()];
      palm.position = {width / 4 * static_cast<float>(index), height + 65};
      palm.color = 0xff000000;
      scene.draws.push_back(std::move(palm));
    }
    shade(0, 40, 0xffffffff, 0xffffffff);
    shade(scene.camera.height - 40, scene.camera.height, 0xffffffff, 0xffffffff);

    struct Glyph {
      PixelRect source;
      float advance;
      float offset;
    };
    const auto font = [&](std::string_view name) {
      const auto directory = root / "fonts";
      auto* definition = readXML(resourcePath(directory, name, ".font.gmx"), @"font");
      const auto image = directory / localPath(text(field(definition, @"image")));
      auto* glyphs = [[definition elementsForName:@"glyphs"] firstObject];
      std::map<int, Glyph> atlas;
      for (NSXMLElement* glyph in [glyphs elementsForName:@"glyph"]) {
        atlas.emplace(number<int>(attribute(glyph, @"character")), Glyph{
            {number<int>(attribute(glyph, @"x")), number<int>(attribute(glyph, @"y")),
             number<int>(attribute(glyph, @"w")), number<int>(attribute(glyph, @"h"))},
            number<float>(attribute(glyph, @"shift")), number<float>(attribute(glyph, @"offset"))});
      }
      return [&, image, atlas = std::move(atlas)](std::string_view label, glm::vec2 anchor, float scale,
                                                float alignment, std::uint32_t tint) {
        float advance = 0;
        for (const char letter : label) advance += atlas.at(letter).advance;
        auto cursor = anchor - glm::vec2(advance * scale * alignment, 0);
        for (const char letter : label) {
          const auto& glyph = atlas.at(letter);
          if (letter != ' ') {
            const auto position = cursor + glm::vec2(glyph.offset * scale, 0);
            scene.draws.push_back({image, glyph.source, position + glm::vec2(1, 1), {},
                                   {scale, scale}, 0, 0xff000000});
            scene.draws.push_back({image, glyph.source, position, {}, {scale, scale}, 0, tint});
          }
          cursor.x += glyph.advance * scale;
        }
      };
    };
    const auto points = font("fntPointShow");
    const auto chapter = font("fntChapter");
    chapter("THE METRO", {width / 2, 8}, 0.54F, 0.5F, 0xffffffff);
    const auto row = [&](std::string_view label, int value, float y) {
      points(label, {60, y}, 0.75F, 0, 0xffdb97ff);
      points(std::to_string(value), {width - 70, y}, 0.75F, 1, 0xfff5ffff);
    };
    row("KILLINGS", summary.kills.points, 51);
    row("BOLDNESS", summary.boldness, 67);
    row("COMBOS", summary.combos, 83);
    row("TIME BONUS", summary.timeBonus(), 99);
    row("FLEXIBILITY", summary.flexibility, 115);
    row("MOBILITY", summary.mobility, 131);
    row("SPECIAL", summary.special, 147);
    const auto totalColor = summary.total() >= MissionResults::parScore ? 0xff8dffb0 : 0xffaaaaff;
    points("TOTAL / PAR", {168, 171}, 0.72F, 0.5F, 0xffedfbff);
    chapter(std::to_string(summary.total()) + "/" + std::to_string(MissionResults::parScore),
            {168, 190}, 0.60F, 0.5F, totalColor);
    points("GRADE", {352, 171}, 0.72F, 0.5F, 0xffedfbff);
    chapter(summary.grade(), {352, 187}, 0.76F, 0.5F, 0xff8cffff);
    points(std::to_string(summary.kills.defeated) + " DEFEATED", {60, height - 26}, 0.6F, 0, 0xffd5d5d5);
    points("R  RETRY", {width - 70, height - 26}, 0.6F, 1, 0xffd5d5d5);
    return scene;
  }
}

WalkRoom loadWalkRoom(const std::filesystem::path& path) {
  WalkRoom room;
  const auto file = path.filename();
  if (file == "rmTrainstationEntrance.room.gmx") room.title = "The Metro — Station entrance";
  else if (file == "rmTrainstationDownstairs.room.gmx") room.title = "The Metro — Downstairs";
  else if (file == "rmAlley.room.gmx") room.title = "The Metro — Alley";
  else room.title = file.stem().stem().string();
  room.scenery = loadScene(path, SceneView::Room, &room);
  if (!room.enemies.empty() || room.dumpster) {
    const auto& mask = room.enemyAssets.art(room.dumpster ? EnemySprite::HoboBat : EnemySprite::Club).mask;
    const auto clearance = std::max({std::abs(mask.left), std::abs(mask.right),
                                     std::abs(mask.top), std::abs(mask.bottom)});
    if (room.train) {
      auto& train = *room.train;
      if (train.draw.texture.empty() || train.frames.size() != 13) {
        throw std::runtime_error("Missing Metro train sprite or subway door frames");
      }
      train.openObstacles = room.obstacles;
      train.openNavigation = NavigationGrid(room.scenery.camera.width, room.scenery.camera.height,
                                             train.openObstacles, clearance);
      room.obstacles.push_back(train.bounds);
    }
    room.navigation = NavigationGrid(room.scenery.camera.width, room.scenery.camera.height, room.obstacles, clearance);
  }
  if (room.body.empty() || room.legs.empty()) {
    throw std::runtime_error("The room has no supported player spawn and walking frames: " + path.string());
  }
  if (room.view.width <= 0 || room.view.height <= 0) throw std::runtime_error("Invalid walk camera: " + path.string());
  return room;
}

WalkGeometry WalkRoom::geometry(const WalkRoomState& state) const {
  if (train && state.train && !state.train->solid) return {train->openObstacles, train->openNavigation};
  return {obstacles, navigation};
}

glm::vec2 WalkRoom::arrivalFrom(const std::filesystem::path& previous) const {
  if (stairs && stairs->destination.filename() == previous.filename()) return stairs->arrival;
  return spawn;
}

}
