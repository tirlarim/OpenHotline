#pragma once
#include "scene/Collision.hpp"
#include "scene/GmxScene.hpp"
#include "scene/Text.hpp"
#include <types/types.h>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace oh::gmx {

struct Object {
  // Empty names stand for nothing.
  std::string sprite;
  std::string mask;
  std::string parent;
  i32 depth = 0;
  bool visible = true;
  bool solid = false;
};

struct Sprite {
  // The names of the images in the atlas.
  std::vector<std::filesystem::path> frames;
  PixelRect source;
  glm::vec2 origin;
  // Relative to the origin.
  CollisionBox mask;
  // The boxes of a precise mask, relative to the origin. Empty when the mask is the shape.
  std::vector<CollisionBox> shape;
};

struct SoundFile {
  std::filesystem::path file;
  // Linear gain.
  f32 volume = 1;
};

// The descriptions of the sprites, objects, fonts and sounds. The build bakes them from the JSON files in resources/.
// The files need no parsing, so a lookup reads only the fields of one resource.
class Catalog {
public:
  // Opens the catalog once and keeps it. The root is the directory above the rooms. Call this from the main thread.
  static const Catalog& of(const std::filesystem::path& root);

  Object object(std::string_view name) const;
  Sprite sprite(std::string_view name) const;
  Font font(std::string_view name) const;
  SoundFile sound(std::string_view name) const;
  std::filesystem::path music(std::string_view name) const;

private:
  explicit Catalog(std::filesystem::path root);
  std::vector<u8> read(std::string_view file) const;

  std::filesystem::path root_;
  std::vector<u8> sprites_;
  std::vector<u8> objects_;
  std::vector<u8> fonts_;
  std::vector<u8> sounds_;
};

Font loadFont(const std::filesystem::path& root, std::string_view name);

}
