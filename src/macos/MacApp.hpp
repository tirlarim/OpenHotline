#pragma once

#include "scene/RoomId.hpp"

#include <types/types.h>

#include <filesystem>
#include <optional>

namespace openhotline {

struct GmxScene;

// The directory with the rooms of the app bundle.
std::filesystem::path bundledRooms();
i32 runMacApp(const GmxScene& scene, const std::filesystem::path& capture = {});
// Starts with the title screen, or in the given room without one.
i32 runWalkApp(const std::filesystem::path& rooms, std::optional<RoomId> start);

}
