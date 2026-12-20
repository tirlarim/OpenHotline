#include "GmxResources.hpp"

#include "scene/CityDrive.hpp"

namespace openhotline {

CityArt loadCityArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    gmx::Resources resources(directory.parent_path());
    return {resources.animation("sprHouse", 0), resources.animation("sprPalmTrees", 0), resources.animation("sprNoise", 0)};
  }
}

}
