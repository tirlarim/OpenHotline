#pragma once

#include "scene/RoomId.hpp"

#include <types/types.h>

#include <filesystem>
#include <optional>
#include <string>

namespace oh {

struct GmxScene;

// The directory with the rooms of the app bundle.
std::filesystem::path bundledRooms();
// Shows the scene, or writes it to a file.
i32 runMacApp(const GmxScene& scene, const std::filesystem::path& rooms, const std::filesystem::path& capture = {});
// Measures one room, or all of them without a room.
i32 runProfile(const std::filesystem::path& rooms, std::optional<RoomId> room);
struct WalkAppOptions {
  // Without a language the game follows the options and the system.
  std::string language;
  bool fullScreen = false;
  // Turns the workaround for the purple stripes off.
  bool compressFrames = false;
  bool noSound = false;
  // The game keeps this choice for the next start.
  std::optional<bool> skipBossTalk;
};
// Starts with the title screen, or in the given room without one.
i32 runWalkApp(const std::filesystem::path& rooms, std::optional<RoomId> start, const WalkAppOptions& options = {});

}
