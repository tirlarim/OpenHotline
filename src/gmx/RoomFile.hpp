#pragma once

#include "room_generated.h"
#include "scene/GmxScene.hpp"

#include <types/types.h>

#include <filesystem>
#include <vector>

namespace openhotline::gmx {

inline constexpr u32 roomVersion = 1;

std::vector<u8> importGmxRoom(const std::filesystem::path& path);

class RoomFile {
public:
  explicit RoomFile(const std::filesystem::path& path);
  const roomdata::Room& data() const { return *roomdata::GetRoom(bytes_.data()); }

private:
  std::vector<u8> bytes_;
};

PixelRect roomRect(const roomdata::Rect& rect);

}
