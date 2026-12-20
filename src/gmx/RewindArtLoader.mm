#include "Catalog.hpp"
#include "GmxResources.hpp"

#include "scene/Rewind.hpp"

namespace oh {

RewindArt loadRewindArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    return {gmx::loadFont(root, "fntDate"), resources.animation("sprMagnetic", 0)};
  }
}

}
