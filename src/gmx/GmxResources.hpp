#pragma once

#include "Catalog.hpp"

#include <types/types.h>

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace openhotline::gmx {

// Keeps the descriptions that a loader has read. Returned references stay valid.
class Resources {
public:
  // The root is the directory above the rooms.
  explicit Resources(const std::filesystem::path& root) : catalog_(Catalog::of(root)) {}

  const Object& object(std::string_view name);
  const Sprite& sprite(std::string_view name);
  const std::filesystem::path& background(std::string_view name);

  bool inherits(std::string_view object, std::string_view ancestor);
  void setSprite(SpriteDraw& draw, std::string_view name, i32 frame);
  std::vector<SpriteDraw> animation(std::string_view sprite, i32 depth);

private:
  const Catalog& catalog_;
  std::map<std::string, Object, std::less<>> objects_;
  std::map<std::string, Sprite, std::less<>> sprites_;
  std::map<std::string, std::filesystem::path, std::less<>> backgrounds_;
};

// The axis-aligned bounds of a sprite mask at its place in the room.
CollisionBox placedMask(CollisionBox mask, const SpriteDraw& draw);

}
