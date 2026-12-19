#include "Fonts.hpp"
#include "GmxResources.hpp"

#include "scene/ChapterTitle.hpp"

namespace openhotline {

ChapterTitleArt loadChapterTitleArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    return {gmx::loadFont(root, "fntMenu"), gmx::loadFont(root, "fntChapter"), gmx::loadFont(root, "fntDate"),
            resources.animation("sprHouse", 0), resources.animation("sprPalmTrees", 0)};
  }
}

}
