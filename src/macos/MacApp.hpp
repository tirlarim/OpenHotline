#pragma once

#include <types/types.h>

#include <filesystem>

namespace openhotline {

struct GmxScene;

std::filesystem::path defaultGmxRoom();
i32 runMacApp(const GmxScene& scene, const std::filesystem::path& capture = {});
// Starts with the title screen, or in the room without one.
i32 runWalkApp(std::filesystem::path roomPath, bool titleScreen);

}
