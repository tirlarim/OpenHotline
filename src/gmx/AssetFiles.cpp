#include "AssetFiles.hpp"

#include <utility>

namespace openhotline::gmx {
namespace {

thread_local AssetFiles* collector = nullptr;

}

AssetFiles::AssetFiles() : previous_(std::exchange(collector, this)) {}
AssetFiles::~AssetFiles() { collector = previous_; }

AssetFiles* AssetFiles::current() { return collector; }

void recordAssetFile(const std::filesystem::path& path) {
  if (collector) collector->paths.insert(path);
}

}
