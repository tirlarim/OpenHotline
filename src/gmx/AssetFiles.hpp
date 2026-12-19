#pragma once

#include "Definitions.hpp"

#include <filesystem>
#include <set>

namespace openhotline::gmx {

using AssetPaths = std::set<std::filesystem::path>;

// Collects the files and the definitions that the game loaders use while the asset packer runs them.
class AssetFiles {
public:
  AssetFiles();
  ~AssetFiles();
  AssetFiles(const AssetFiles&) = delete;
  AssetFiles& operator=(const AssetFiles&) = delete;

  // The collector of this thread. The game has none.
  static AssetFiles* current();

  AssetPaths paths;
  Definitions definitions;

private:
  AssetFiles* previous_;
};

void recordAssetFile(const std::filesystem::path& path);

}
