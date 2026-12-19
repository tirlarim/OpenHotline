#include "Definitions.hpp"

#include "scene/ChapterTitle.hpp"

namespace openhotline {

ChapterTitleArt loadChapterTitleArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    return {gmx::loadFont(root, "fntMenu"), gmx::loadFont(root, "fntChapter"), gmx::loadFont(root, "fntDate"),
            loadCityArt(directory)};
  }
}

}
