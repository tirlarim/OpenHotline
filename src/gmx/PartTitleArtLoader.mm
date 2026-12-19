#include "Definitions.hpp"

#include "scene/PartTitle.hpp"

namespace openhotline {

PartTitleArt loadPartTitleArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    return {gmx::loadFont(directory.parent_path(), "fntPart")};
  }
}

}
