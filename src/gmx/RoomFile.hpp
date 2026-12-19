#pragma once

#include "room_generated.h"
#include "scene/GmxScene.hpp"

#include <types/types.h>

#include <filesystem>
#include <vector>

namespace openhotline::gmx {

// Raise this together with ROOM_VERSION in scripts/import_gmx.py when every room needs a new field.
// The build then rejects the rooms without it.
inline constexpr u32 roomVersion = 3;

class RoomFile {
public:
  explicit RoomFile(const std::filesystem::path& path);
  const roomdata::Room& data() const { return *roomdata::GetRoom(bytes_.data()); }

private:
  std::vector<u8> bytes_;
};

PixelRect roomRect(const roomdata::Rect& rect);
// The room that stairs or a car lead to, or an empty path.
std::filesystem::path destinationPath(const std::filesystem::path& directory, const roomdata::Placement& placement);

}
