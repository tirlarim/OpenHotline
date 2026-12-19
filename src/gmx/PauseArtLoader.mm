#include "Fonts.hpp"

#include "scene/PauseMenu.hpp"

namespace openhotline {

PauseArt loadPauseArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    return {.title = gmx::loadFont(root, "fntUnlock"), .menu = gmx::loadFont(root, "fntMenu")};
  }
}

}
