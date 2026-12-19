#include "GmxXml.hpp"

#include "AssetFiles.hpp"

#include <algorithm>
#include <limits>

namespace openhotline::gmx {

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

u32 color(NSString* value) {
  const auto packed = number<i64>(value, 0xffffffff);
  if (packed < std::numeric_limits<i32>::min() || packed > std::numeric_limits<u32>::max()) {
    throw RuntimeError("Invalid GMX color");
  }
  return static_cast<u32>(packed);
}

glm::vec2 position(NSXMLElement* element) {
  return {number<f32>(attribute(element, @"x")), number<f32>(attribute(element, @"y"))};
}

glm::vec2 scale(NSXMLElement* element) {
  return {number<f32>(attribute(element, @"scaleX"), 1), number<f32>(attribute(element, @"scaleY"), 1)};
}

PixelRect camera(NSXMLElement* room, SceneView mode) {
  if (mode == SceneView::Camera && number<i32>(field(room, @"enableViews"))) {
    auto* views = [[room elementsForName:@"views"] firstObject];
    for (NSXMLElement* view in [views elementsForName:@"view"]) {
      if (!number<i32>(attribute(view, @"visible"))) continue;
      return {number<i32>(attribute(view, @"xview")), number<i32>(attribute(view, @"yview")),
              number<i32>(attribute(view, @"wview")), number<i32>(attribute(view, @"hview"))};
    }
  }
  return {0, 0, number<i32>(field(room, @"width")), number<i32>(field(room, @"height"))};
}

bool defined(std::string_view name) {
  return !name.empty() && name != "<undefined>";
}

std::filesystem::path localPath(std::string_view value) {
  std::string normalized(value);
  std::ranges::replace(normalized, '\\', '/');
  const std::filesystem::path path(normalized);
  if (path.empty() || path.is_absolute() || normalized.contains(':') ||
      std::ranges::any_of(path, [](const auto& part) { return part == ".."; })) {
    throw RuntimeError("Invalid relative GMX resource path: {}", normalized);
  }
  return path;
}

std::filesystem::path resourcePath(const std::filesystem::path& directory, std::string_view name, std::string_view suffix) {
  const auto relative = localPath(name);
  if (relative.has_parent_path() || relative == ".") throw RuntimeError("Invalid GMX resource name: {}", name);
  return directory / fmt::format("{}{}", name, suffix);
}

NSXMLElement* readXML(const std::filesystem::path& path, NSString* rootName) {
  NSURL* url = [NSURL fileURLWithPath:@(path.c_str())];
  NSError* error = nil;
  auto* document = [[NSXMLDocument alloc] initWithContentsOfURL:url
      options:NSXMLNodeLoadExternalEntitiesNever error:&error];
  if (![document.rootElement.name isEqualToString:rootName]) {
    const auto* detail = error ? error.localizedDescription.UTF8String : "unexpected XML root element";
    throw RuntimeError("{}: {}", path.string(), detail);
  }
  recordAssetFile(path);
  return document.rootElement;
}

}
