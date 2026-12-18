#include "GmxScene.hpp"

#import <Foundation/Foundation.h>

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
  int depth = 0;
  bool visible = true;
};

StaticObject readObject(const std::filesystem::path& root, std::string_view objectName) {
  auto* object = readXML(resourcePath(root / "objects", objectName, ".object.gmx"), @"object");
  return {text(field(object, @"spriteName")), number<int>(field(object, @"depth")),
          number<int>(field(object, @"visible"), 1) != 0};
}

struct StaticSprite {
  std::map<int, std::filesystem::path> frames;
  PixelRect source;
  Point origin;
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

  auto* frames = [[sprite elementsForName:@"frames"] firstObject];
  for (NSXMLElement* frame in [frames elementsForName:@"frame"]) {
    result.frames.emplace(number<int>(attribute(frame, @"index")), directory / localPath(text(frame.stringValue)));
  }
  return result;
}

Point position(NSXMLElement* element) {
  return {number<float>(attribute(element, @"x")), number<float>(attribute(element, @"y"))};
}

Point scale(NSXMLElement* element) {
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

Point spriteOffset(std::string_view object) {
  // These door objects shift their placed position in their Create event.
  if (object == "objDoorH") return {0, 5};
  if (object == "objDoorV") return {5, 0};
  return {};
}

}

GmxScene loadGmxScene(const std::filesystem::path& roomPath, SceneView view) {
  @autoreleasepool {
    auto* room = readXML(roomPath, @"room");
    const auto root = roomPath.parent_path().parent_path();
    GmxScene result;
    result.camera = camera(room, view);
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
    const auto setSprite = [&](SpriteDraw& draw, std::string_view name, int index) {
      auto found = sprites.find(name);
      if (found == sprites.end()) found = sprites.emplace(name, readSprite(root / "sprites", name)).first;
      const auto& sprite = found->second;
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
      auto found = objects.find(name);
      if (found == objects.end()) found = objects.emplace(name, readObject(root, name)).first;
      const auto& object = found->second;
      const auto code = text(attribute(item, @"code"));
      const auto values = creationAssignments(code);
      if (!literal(assigned(values, "visible"), static_cast<int>(object.visible))) continue;

      SpriteDraw draw;
      const auto offset = spriteOffset(name);
      draw.position = position(item);
      draw.position.x += offset.x;
      draw.position.y += offset.y;
      draw.scale = scale(item);
      draw.scale = {scalar(values, "image_xscale", draw.scale.x), scalar(values, "image_yscale", draw.scale.y)};
      draw.rotation = scalar(values, "image_angle", number<float>(attribute(item, @"rotation")));
      draw.color = color(attribute(item, @"colour"));
      draw.depth = literal(assigned(values, "depth"), object.depth);

      if (name == "objShadowH" || name == "objShadowV") {
        // Their Draw events subtract a gradient from the floor.
        draw.source = {0, 0, 16, 16};
        draw.color = shadowColor(assigned(values, "color1"));
        draw.shadow = ShadowGradient{shadowColor(assigned(values, "color2")), name == "objShadowH"};
        result.draws.push_back(std::move(draw));
        continue;
      }

      const auto override = assigned(values, "sprite_index");
      const std::string_view spriteName = identifier(override) ? override : std::string_view(object.sprite);
      if (spriteName.empty() || spriteName == "<undefined>") continue;
      if (name == "objEnemyIdlePee") draw.rotation = scalar(values, "direction", draw.rotation);
      setSprite(draw, spriteName, literal(assigned(values, "image_index"), 0));
      result.draws.push_back(std::move(draw));
    }

    std::ranges::stable_sort(result.draws, std::ranges::greater{}, &SpriteDraw::depth);
    return result;
  }
}

}
