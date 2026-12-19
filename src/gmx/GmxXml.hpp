#pragma once

#include "errors/RuntimeError.hpp"
#include "scene/GmxScene.hpp"

#include <types/types.h>

#import <Foundation/Foundation.h>

#include <charconv>
#include <cmath>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace openhotline::gmx {

NSString* attribute(NSXMLElement* element, NSString* key);
NSString* field(NSXMLElement* element, NSString* key);
std::string text(NSString* value);

template<typename T>
T number(NSString* value, T fallback = {}) {
  if (!value) return fallback;
  const auto characters = text(value);
  const auto* const last = characters.data() + characters.size();
  T result{};
  const auto [end, error] = std::from_chars(characters.data(), last, result);
  if (error != std::errc{} || end != last) throw RuntimeError("Invalid GMX number: {}", characters);
  if constexpr (std::is_floating_point_v<T>) {
    if (!std::isfinite(result)) throw RuntimeError("Non-finite GMX number");
  }
  return result;
}

u32 color(NSString* value);
glm::vec2 position(NSXMLElement* element);
glm::vec2 scale(NSXMLElement* element);
PixelRect camera(NSXMLElement* room, SceneView mode);

// GMX writes "<undefined>" for an empty resource reference.
bool defined(std::string_view name);

// Both reject paths that would leave the GMX project.
std::filesystem::path localPath(std::string_view value);
std::filesystem::path resourcePath(const std::filesystem::path& directory, std::string_view name, std::string_view suffix);

NSXMLElement* readXML(const std::filesystem::path& path, NSString* rootName);

}
