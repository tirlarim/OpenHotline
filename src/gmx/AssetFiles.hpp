#pragma once

#include <filesystem>
#include <map>

namespace openhotline::gmx {

enum class AssetUse { Default, ExactPixels };
using AssetPaths = std::map<std::filesystem::path, AssetUse>;

// Collect the paths the game loaders resolve when the asset packer opens the game data.
class AssetFiles {
public:
  AssetFiles();
  ~AssetFiles();
  AssetFiles(const AssetFiles&) = delete;
  AssetFiles& operator=(const AssetFiles&) = delete;

  const AssetPaths& paths() const { return paths_; }

private:
  AssetPaths paths_;
  AssetPaths* previous_;
};

void recordAssetFile(const std::filesystem::path& path, AssetUse use = AssetUse::Default);

}
