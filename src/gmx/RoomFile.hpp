#pragma once

#include "room_generated.h"
#include "scene/GmxScene.hpp"
#include "scene/RoomId.hpp"

#include <types/types.h>

#include <filesystem>
#include <vector>

namespace openhotline::gmx {

// Raise this together with the default in room.fbs when the importer fills a new field.
// Rooms that were exported before then lack the field, so the build rejects them.
inline constexpr u32 roomVersion = 2;

std::vector<u8> importGmxRoom(const std::filesystem::path& path);

class RoomFile {
public:
  explicit RoomFile(const std::filesystem::path& path);
  const roomdata::Room& data() const { return *roomdata::GetRoom(bytes_.data()); }

private:
  std::vector<u8> bytes_;
};

PixelRect roomRect(const roomdata::Rect& rect);
RoomId roomOf(roomdata::Destination destination);
roomdata::Destination destinationOf(RoomId room);

}
