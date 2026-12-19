#include "AssetFiles.hpp"

#include <utility>

namespace openhotline::gmx {
namespace {

thread_local AssetPaths* currentPaths = nullptr;

}

AssetFiles::AssetFiles() : previous_(std::exchange(currentPaths, &paths_)) {}
AssetFiles::~AssetFiles() { currentPaths = previous_; }

void recordAssetFile(const std::filesystem::path& path, AssetUse use) {
  if (!currentPaths) return;
  auto [entry, inserted] = currentPaths->try_emplace(path, use);
  if (!inserted && use == AssetUse::ExactPixels) entry->second = use;
}

}
