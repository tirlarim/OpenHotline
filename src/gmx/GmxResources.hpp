#pragma once

#include "Catalog.hpp"

#include <types/types.h>

#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace oh::gmx {

// Keeps the descriptions that a loader has read. Returned references stay valid.
class Resources {
public:
  // The root is the directory above the rooms.
  explicit Resources(const std::filesystem::path& root) : catalog_(Catalog::of(root)) {}

  const Object& object(std::string_view name);
  const Sprite& sprite(std::string_view name);

  bool inherits(std::string_view object, std::string_view ancestor);
  void setSprite(SpriteDraw& draw, std::string_view name, i32 frame);
  std::vector<SpriteDraw> animation(std::string_view sprite, i32 depth);

  // Every picture that a loader has asked for can appear in the room, so its depth needs a layer between the parts of the
  // scenery. Call this for a picture that does not come from here.
  void addDepth(i32 depth) { depths_.insert(depth); }
  const std::set<i32, std::greater<>>& depths() const { return depths_; }

private:
  const Catalog& catalog_;
  std::map<std::string, Object, std::less<>> objects_;
  std::map<std::string, Sprite, std::less<>> sprites_;
  std::set<i32, std::greater<>> depths_;
};

// The axis-aligned bounds of a sprite mask at its place in the room.
CollisionBox placedMask(CollisionBox mask, const SpriteDraw& draw);

}
