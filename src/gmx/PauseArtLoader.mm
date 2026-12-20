#include "Catalog.hpp"
#include "GmxResources.hpp"

#include "scene/PauseMenu.hpp"

#include <fmt/format.h>

namespace oh {

PauseArt loadPauseArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    PuzzleArt puzzle{.letters = resources.animation("sprLetters", 0), .socket = resources.animation("sprLetterSocket", 0),
                     .cursor = resources.animation("sprCursor", 0).front()};
    // objLetterSocket draws itself with this opacity.
    for (auto& frame : puzzle.socket) frame.color = 0xccffffff;
    // scrGetLetterSprite, in the order of the frames of sprLetters.
    constexpr std::array<std::string_view, glyphCount> placed{"sprI", "sprW", "sprA", "sprS", "sprB", "sprO",
                                                              "sprR", "sprN", "sprT", "sprH", "sprE", "sprU"};
    for (usize glyph = 0; glyph < glyphCount; ++glyph) {
      puzzle.placed[glyph] = resources.animation(placed[glyph], 0);
      puzzle.glow[glyph] = resources.animation(fmt::format("{}Glow", placed[glyph]), 0).front();
    }
    return {.title = gmx::loadFont(root, "fntUnlock"), .menu = gmx::loadFont(root, "fntMenu"), .puzzle = std::move(puzzle)};
  }
}

}
