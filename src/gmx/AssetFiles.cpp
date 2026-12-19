#include "AssetFiles.hpp"

#include <utility>

namespace openhotline::gmx {
namespace {

thread_local AssetPaths* currentPaths = nullptr;

}

AssetFiles::AssetFiles() : previous_(std::exchange(currentPaths, &paths_)) {}
AssetFiles::~AssetFiles() { currentPaths = previous_; }

void recordAssetFile(const std::filesystem::path& path) {
  if (currentPaths) currentPaths->insert(path);
}

}
