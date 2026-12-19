#pragma once

#include "scene/RoomId.hpp"

#import <Metal/Metal.h>

#include <filesystem>
#include <span>

namespace openhotline {

// Loads the rooms one after another in one session, plays a few seconds of each without a window, and logs
// how long the loading and the frames take. All textures are loaded first, as in the game.
void profileRooms(const std::filesystem::path& rooms, std::span<const RoomId> order, id<MTLLibrary> shaders);

}
