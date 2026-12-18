#pragma once

#include <filesystem>

namespace openhotline {

struct GmxScene;

std::filesystem::path defaultGmxRoom();
int runMacApp(const GmxScene& scene, const std::filesystem::path& capture = {});
int runWalkApp(std::filesystem::path roomPath);

}
