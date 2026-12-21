#include "PngImage.hpp"
#include <types/types.h>
#import <AppKit/AppKit.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <set>
#include <utility>

namespace oh::test {
namespace {

TEST(IconTest, HasEverySizeWithSharpPixels) {
  const auto source = readPng(OPENHOTLINE_TEST_RESOURCES "/icons/OpenHotline.png");
  ASSERT_EQ(source.width, source.height);
  std::set<std::pair<i32, i32>> sizes;
  for (NSImageRep* picture in [NSImageRep imageRepsWithContentsOfFile:@OPENHOTLINE_TEST_ICON]) {
    const auto side = static_cast<i32>(picture.pixelsWide);
    sizes.emplace(static_cast<i32>(picture.size.width), side);
    auto* bitmap = (NSBitmapImageRep*)picture;
    ASSERT_TRUE([bitmap isKindOfClass:NSBitmapImageRep.class]);
    // A larger icon has one pixel of the source in each place. A smaller one takes any of those that it covers, but no mix of them.
    const auto covered = std::max(1, source.width / side);
    const auto sharp = [&](i32 x, i32 y) {
      NSUInteger color[4]{};
      [bitmap getPixel:color atX:x y:y];
      for (i32 row = 0; row < covered; ++row) {
        for (i32 column = 0; column < covered; ++column) {
          const auto left = x * source.width / side + column;
          const auto top = y * source.height / side + row;
          if (std::equal(color, color + 3, &source.pixels[static_cast<usize>(top * source.width + left) * 4])) return true;
        }
      }
      return false;
    };
    i32 blurred = 0;
    for (i32 y = 0; y < side; ++y) {
      for (i32 x = 0; x < side; ++x) blurred += !sharp(x, y);
    }
    EXPECT_EQ(blurred, 0) << "in the icon of " << side << " pixels";
  }
  const std::set<std::pair<i32, i32>> expected{{16, 16}, {16, 32}, {32, 32}, {32, 64}, {128, 128}, {128, 256}, {256, 256}, {256, 512}, {512, 512}, {512, 1'024}};
  EXPECT_EQ(sizes, expected);
}

TEST(IconTest, TheIpadGetsOneOpaquePictureWithSharpPixels) {
  const auto source = readPng(OPENHOTLINE_TEST_RESOURCES "/icons/OpenHotline.png");
  auto* picture = (NSBitmapImageRep*)[NSBitmapImageRep imageRepWithContentsOfFile:@OPENHOTLINE_TEST_IPAD_ICON];
  ASSERT_TRUE([picture isKindOfClass:NSBitmapImageRep.class]);
  constexpr i32 side = 1'024;
  ASSERT_EQ(picture.pixelsWide, side);
  ASSERT_EQ(picture.pixelsHigh, side);
  // The iPad refuses an icon that may be transparent.
  EXPECT_FALSE(picture.hasAlpha);
  i32 blurred = 0;
  for (i32 y = 0; y < side; ++y) {
    for (i32 x = 0; x < side; ++x) {
      NSUInteger color[4]{};
      [picture getPixel:color atX:x y:y];
      const auto at = static_cast<usize>(y * source.height / side * source.width + x * source.width / side) * 4;
      blurred += !std::equal(color, color + 3, &source.pixels[at]);
    }
  }
  EXPECT_EQ(blurred, 0);
}

}
}
