#include "GmxScene.hpp"

#import <Foundation/Foundation.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

namespace openhotline {
namespace {

NSString* attribute(NSXMLElement* element, NSString* key) {
  return [element attributeForName:key].stringValue;
}

NSString* field(NSXMLElement* element, NSString* key) {
  return [[element elementsForName:key] firstObject].stringValue;
}

std::string_view text(NSString* value) {
  auto* trimmed = [value stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
  return trimmed ? std::string_view(trimmed.UTF8String) : std::string_view{};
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

PixelRect camera(NSXMLElement* room) {
  if (number<int>(field(room, @"enableViews"))) {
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
  std::filesystem::path texture;
  PixelRect source;
  Point origin;
  int depth = 0;
};

StaticObject readObject(const std::filesystem::path& root, std::string_view objectName) {
  const auto path = resourcePath(root / "objects", objectName, ".object.gmx");
  auto* object = readXML(path, @"object");
  const auto spriteName = text(field(object, @"spriteName"));
  if (!number<int>(field(object, @"visible"), 1) || spriteName.empty() || spriteName == "<undefined>") {
    return {};
  }

  const auto directory = root / "sprites";
  auto* sprite = readXML(resourcePath(directory, spriteName, ".sprite.gmx"), @"sprite");
  auto* frames = [[sprite elementsForName:@"frames"] firstObject];
  for (NSXMLElement* frame in [frames elementsForName:@"frame"]) {
    if (number<int>(attribute(frame, @"index")) != 0) continue;
    const PixelRect source{0, 0, number<int>(field(sprite, @"width")), number<int>(field(sprite, @"height"))};
    if (source.width <= 0 || source.height <= 0) {
      throw std::runtime_error("Invalid GMX sprite dimensions: " + std::string(spriteName));
    }
    return {directory / localPath(text(frame.stringValue)), source,
            {number<float>(field(sprite, @"xorig")), number<float>(field(sprite, @"yorig"))},
            number<int>(field(object, @"depth"))};
  }
  throw std::runtime_error("GMX sprite has no frame zero: " + std::string(spriteName));
}

Point position(NSXMLElement* element) {
  return {number<float>(attribute(element, @"x")), number<float>(attribute(element, @"y"))};
}

Point scale(NSXMLElement* element) {
  return {number<float>(attribute(element, @"scaleX"), 1), number<float>(attribute(element, @"scaleY"), 1)};
}

}

GmxScene loadGmxScene(const std::filesystem::path& roomPath) {
  @autoreleasepool {
    auto* room = readXML(roomPath, @"room");
    const auto root = roomPath.parent_path().parent_path();
    GmxScene result;
    result.camera = camera(room);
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
      const PixelRect source{number<int>(attribute(item, @"xo")), number<int>(attribute(item, @"yo")),
                             number<int>(attribute(item, @"w")), number<int>(attribute(item, @"h"))};
      if (source.x < 0 || source.y < 0 || source.width <= 0 || source.height <= 0) {
        throw std::runtime_error("Invalid GMX tile rectangle: " + roomPath.string());
      }
      result.draws.push_back({getBackground(text(attribute(item, @"bgName"))), source, position(item), {},
                              scale(item), 0, color(attribute(item, @"colour")),
                              number<int>(attribute(item, @"depth"))});
    }

    std::map<std::string, StaticObject, std::less<>> objects;
    auto* instances = [[room elementsForName:@"instances"] firstObject];
    for (NSXMLElement* item in [instances elementsForName:@"instance"]) {
      const auto name = text(attribute(item, @"objName"));
      auto found = objects.find(name);
      if (found == objects.end()) found = objects.emplace(name, readObject(root, name)).first;
      const auto& object = found->second;
      if (object.texture.empty()) continue;
      result.draws.push_back({object.texture, object.source, position(item), object.origin, scale(item),
                              number<float>(attribute(item, @"rotation")), color(attribute(item, @"colour")),
                              object.depth});
    }

    std::ranges::stable_sort(result.draws, std::ranges::greater{}, &SpriteDraw::depth);
    return result;
  }
}

}
