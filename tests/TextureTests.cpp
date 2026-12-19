#include "errors/RuntimeError.hpp"
#include "render/PixelImage.hpp"

#include <types/types.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace openhotline {
namespace {

#ifdef OPENHOTLINE_TEST_PACKED_ROOMS
const std::filesystem::path packed = std::filesystem::path(OPENHOTLINE_TEST_PACKED_ROOMS).parent_path();
const std::filesystem::path source = std::filesystem::path(OPENHOTLINE_TEST_ROOMS).parent_path();

TEST(TextureTest, EveryPackedTextureHasThePixelsOfItsPng) {
  usize textures = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(packed)) {
    EXPECT_NE(entry.path().extension(), ".png");
    if (entry.path().extension() != ".ktx2") continue;
    auto png = source / entry.path().lexically_relative(packed);
    png.replace_extension(".png");
    SCOPED_TRACE(png.filename().string());
    const auto image = readKtxImage(entry.path());
    const auto original = readImage(png);
    ASSERT_EQ(image.width, original.width);
    ASSERT_EQ(image.height, original.height);
    ASSERT_TRUE(image.pixels == original.pixels);
    ++textures;
  }
  EXPECT_GT(textures, 0U);
}

TEST(TextureTest, RejectsDamagedFiles) {
  std::ifstream file(packed / "background/images/tlFloorTiles.ktx2", std::ios::binary);
  ASSERT_TRUE(file);
  const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  const auto path = std::filesystem::path(testing::TempDir()) / "damaged.ktx2";
  const auto read = [&](const std::string& content) {
    std::ofstream(path, std::ios::binary | std::ios::trunc) << content;
    return readKtxImage(path);
  };
  EXPECT_NO_THROW(read(bytes));
  EXPECT_THROW(read(bytes.substr(0, 64)), RuntimeError);
  EXPECT_THROW(read(bytes.substr(0, bytes.size() / 2)), RuntimeError);
  auto changed = bytes;
  changed[12] = 43; // VK_FORMAT_R8G8B8A8_SRGB
  EXPECT_THROW(read(changed), RuntimeError);
  changed = bytes;
  changed[20] = static_cast<char>(changed[20] + 4); // The width no longer matches the pixels.
  EXPECT_THROW(read(changed), RuntimeError);
}
#endif

}
}
