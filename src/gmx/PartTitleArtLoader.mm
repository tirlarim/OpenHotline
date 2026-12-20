#include "Catalog.hpp"

#include "scene/PartTitle.hpp"

namespace oh {

PartTitleArt loadPartTitleArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    return {gmx::loadFont(directory.parent_path(), "fntPart")};
  }
}

}
