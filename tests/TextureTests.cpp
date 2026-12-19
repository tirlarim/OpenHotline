#include "errors/RuntimeError.hpp"
#include "render/BasisTexture.hpp"

#include <types/types.h>

#include <gtest/gtest.h>

#include <fstream>
#include <iterator>

namespace openhotline {
namespace {

TEST(TextureTest, PrefersAstcThenBc7ThenRgba8) {
  EXPECT_EQ(selectTextureFormat(true, true), TextureFormat::Astc4x4);
  EXPECT_EQ(selectTextureFormat(true, false), TextureFormat::Astc4x4);
  EXPECT_EQ(selectTextureFormat(false, true), TextureFormat::Bc7);
  EXPECT_EQ(selectTextureFormat(false, false), TextureFormat::Rgba8);
}

#ifdef OPENHOTLINE_TEST_KTX2
TEST(TextureTest, BundledUastcTranscodesToEveryTarget) {
  std::ifstream file(OPENHOTLINE_TEST_KTX2, std::ios::binary);
  ASSERT_TRUE(file);
  const std::vector<u8> encoded{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  ASSERT_GT(encoded.size(), 64U);
  EXPECT_THROW(transcodeUastc(std::span(encoded).first(64), TextureFormat::Astc4x4, "truncated KTX2"), RuntimeError);

  const auto astc = transcodeUastc(encoded, TextureFormat::Astc4x4, "bundled tiles");
  const auto bc7 = transcodeUastc(encoded, TextureFormat::Bc7, "bundled tiles");
  const auto rgba = transcodeUastc(encoded, TextureFormat::Rgba8, "bundled tiles");

  EXPECT_EQ(astc.width, rgba.width);
  EXPECT_EQ(astc.height, rgba.height);
  EXPECT_EQ(bc7.width, rgba.width);
  EXPECT_EQ(bc7.height, rgba.height);
  EXPECT_EQ(astc.bytesPerRow, static_cast<usize>(rgba.width) * 4);
  EXPECT_EQ(bc7.bytesPerRow, astc.bytesPerRow);
  EXPECT_EQ(rgba.bytesPerRow, astc.bytesPerRow);
  EXPECT_EQ(astc.bytes.size(), rgba.bytes.size() / 4);
  EXPECT_EQ(bc7.bytes.size(), astc.bytes.size());
  EXPECT_NE(bc7.bytes, astc.bytes);
}
#endif

}
}
