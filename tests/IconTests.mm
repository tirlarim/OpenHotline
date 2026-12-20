#include "PngImage.hpp"

#include <types/types.h>

#import <AppKit/AppKit.h>

#include <gtest/gtest.h>

#include <set>
#include <utility>

namespace oh::test {
namespace {

TEST(IconTest, HasEverySizeWithSharpPixels) {
  const auto source = readPng(OPENHOTLINE_TEST_RESOURCES "/icons/OpenHotline.png");
  // The pixel art has 16 cells on each side, and the middle of a cell has its color in every size.
  constexpr i32 cells = 16;
  std::set<std::pair<i32, i32>> sizes;
  for (NSImageRep* picture in [NSImageRep imageRepsWithContentsOfFile:@OPENHOTLINE_TEST_ICON]) {
    const auto side = static_cast<i32>(picture.pixelsWide);
    sizes.emplace(static_cast<i32>(picture.size.width), side);
    auto* bitmap = (NSBitmapImageRep*)picture;
    ASSERT_TRUE([bitmap isKindOfClass:NSBitmapImageRep.class]);
    for (i32 row = 0; row < cells; ++row) {
      for (i32 column = 0; column < cells; ++column) {
        const auto place = [&](i32 cell, i32 length) { return (2 * cell + 1) * length / (2 * cells); };
        const auto* expected = &source.pixels[static_cast<usize>(place(row, source.height) * source.width + place(column, source.width)) * 4];
        NSUInteger color[4]{};
        [bitmap getPixel:color atX:place(column, side) y:place(row, side)];
        // The cells of the source are not perfectly even.
        for (i32 channel = 0; channel < 3; ++channel) EXPECT_NEAR(static_cast<i32>(color[channel]), expected[channel], 3) << side << ": " << column << ", " << row;
      }
    }
  }
  const std::set<std::pair<i32, i32>> expected{{16, 16}, {16, 32}, {32, 32}, {32, 64}, {128, 128}, {128, 256}, {256, 256}, {256, 512}, {512, 512}, {512, 1'024}};
  EXPECT_EQ(sizes, expected);
}

}
}
