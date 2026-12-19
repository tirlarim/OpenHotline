#pragma once

#include "scene/Collision.hpp"
#include "scene/GmxScene.hpp"

#include <types/types.h>

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace openhotline::gmx {

struct Object {
  std::string sprite;
  std::string mask;
  std::string parent;
  i32 depth = 0;
  bool visible = true;
  bool solid = false;
};

struct Sprite {
  std::map<i32, std::filesystem::path> frames;
  PixelRect source;
  glm::vec2 origin;
  CollisionBox mask;
};

// Reads objects, sprites and backgrounds of one GMX project on first use. Returned references stay valid.
class Resources {
public:
  explicit Resources(std::filesystem::path root) : root_(std::move(root)) {}

  const Object& object(std::string_view name);
  const Sprite& sprite(std::string_view name);
  const std::filesystem::path& background(std::string_view name);

  bool inherits(std::string_view object, std::string_view ancestor);
  void setSprite(SpriteDraw& draw, std::string_view name, i32 frame);
  std::vector<SpriteDraw> animation(std::string_view sprite, i32 depth);

private:
  std::filesystem::path root_;
  std::map<std::string, Object, std::less<>> objects_;
  std::map<std::string, Sprite, std::less<>> sprites_;
  std::map<std::string, std::filesystem::path, std::less<>> backgrounds_;
};

// The axis-aligned bounds of a sprite mask at its place in the room.
CollisionBox placedMask(CollisionBox mask, const SpriteDraw& draw);

}
