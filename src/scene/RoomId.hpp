#pragma once

#include <filesystem>
#include <string_view>

namespace openhotline {

// The GMX rooms with their own gameplay rules. Every other room is a plain walk-through.
enum class RoomId { Other, StationEntrance, StationDownstairs, Alley, Score, Startup, ScoreDetails, MaskUnlock, WeaponUnlock };

RoomId roomIdOf(const std::filesystem::path& room);
std::filesystem::path roomPath(const std::filesystem::path& directory, RoomId room);
std::string_view roomTitle(RoomId room);

}
