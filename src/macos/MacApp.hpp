#pragma once

#include <types/types.h>

#include <filesystem>

namespace openhotline {

struct GmxScene;

std::filesystem::path defaultGmxRoom();
i32 runMacApp(const GmxScene& scene, const std::filesystem::path& capture = {});
i32 runWalkApp(std::filesystem::path roomPath);

}
