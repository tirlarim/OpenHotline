#pragma once

#include "scene/Collision.hpp"
#include "scene/GmxScene.hpp"
#include "scene/Text.hpp"

#include <types/types.h>

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

// What the game knows about the original resources besides their pixels and samples.
// The app bundle has one binary catalog with all of it. A GMX checkout has an XML file for each resource.
namespace openhotline::gmx {

// GMX writes "<undefined>" for an empty resource reference.
constexpr bool defined(std::string_view name) {
  return !name.empty() && name != "<undefined>";
}

struct Object {
  std::string sprite;
  std::string mask;
  std::string parent;
  i32 depth = 0;
  bool visible = true;
  bool solid = false;
};

struct Sprite {
  std::vector<std::filesystem::path> frames;
  PixelRect source;
  glm::vec2 origin;
  CollisionBox mask;
};

struct SoundFile {
  std::filesystem::path file;
  // Linear gain.
  f32 volume = 1;
};

struct Definitions {
  std::map<std::string, Object> objects;
  std::map<std::string, Sprite> sprites;
  std::map<std::string, std::filesystem::path> backgrounds;
  std::map<std::string, Font> fonts;
  std::map<std::string, SoundFile> sounds;
};

// The root is the directory above the rooms.
Object readObject(const std::filesystem::path& root, std::string_view name);
Sprite readSprite(const std::filesystem::path& root, std::string_view name);
std::filesystem::path readBackground(const std::filesystem::path& root, std::string_view name);
Font loadFont(const std::filesystem::path& root, std::string_view name);
SoundFile readSound(const std::filesystem::path& root, std::string_view name);

}
