#include "PngImage.hpp"
#include "errors/RuntimeError.hpp"
#include "gmx/AtlasIndex.hpp"
#include "gmx/BinaryFile.hpp"
#include "render/KtxFile.hpp"
#include <types/types.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <vector>

namespace oh {
namespace {

const std::filesystem::path game = std::filesystem::path(OPENHOTLINE_TEST_ROOMS).parent_path();
const std::filesystem::path resources{OPENHOTLINE_TEST_RESOURCES};

class AtlasTest : public testing::Test {
protected:
  void SetUp() override {
    if (!std::filesystem::is_directory(game)) GTEST_SKIP() << "Missing game resources at " << game;
  }
};

TEST_F(AtlasTest, EveryImageHasThePixelsOfItsPng) {
  const auto atlas = readKtx(game / "atlas.ktx2");
  const auto& index = gmx::AtlasIndex::of(game);
  usize images = 0;
  for (const auto* directory : {"sprites", "fonts", "tilesets"}) {
    for (const auto& file : std::filesystem::directory_iterator(resources / directory)) {
      const auto name = file.path().stem();
      if (!index.contains(name)) continue;
      SCOPED_TRACE(name.string());
      const auto png = readPng(file.path());
      const auto& image = index.image(name);
      ASSERT_EQ(image.size, glm::ivec2(png.width, png.height));
      ASSERT_LT(image.layer, atlas.layers);
      // Put the pixels back into an empty image.
      std::vector<u8> pixels(png.pixels.size());
      const auto rowBytes = static_cast<isize>(image.place.width) * 4;
      for (i32 y = 0; y < image.place.height; ++y) {
        const auto source = ((static_cast<isize>(image.layer) * atlas.height + image.place.y + y) * atlas.width + image.place.x) * 4;
        const auto target = (static_cast<isize>(image.offset.y + y) * png.width + image.offset.x) * 4;
        std::copy_n(atlas.pixels.begin() + source, rowBytes, pixels.begin() + target);
      }
      ASSERT_TRUE(pixels == png.pixels);
      ++images;
    }
  }
  EXPECT_GT(images, 2'000U);
}

TEST(KtxFileTest, KeepsEveryLayer) {
  PixelLayers image{3, 2, 4, {}};
  for (usize index = 0; index < 3 * 2 * 4 * 4; ++index) image.pixels.push_back(static_cast<u8>(index * 37));
  const auto path = std::filesystem::path(testing::TempDir()) / "layers.ktx2";
  writeKtx(path, image);
  const auto copy = readKtx(path);
  EXPECT_EQ(copy.width, 3U);
  EXPECT_EQ(copy.height, 2U);
  EXPECT_EQ(copy.layers, 4U);
  EXPECT_EQ(copy.pixels, image.pixels);
}

TEST(KtxFileTest, RejectsDamagedFiles) {
  const auto path = std::filesystem::path(testing::TempDir()) / "damaged.ktx2";
  writeKtx(path, {8, 8, 1, std::vector<u8>(8 * 8 * 4, 200)});
  const auto bytes = gmx::readBinaryFile(path);
  const auto read = [&](std::vector<u8> content) {
    gmx::writeBinaryFile(path, content);
    return readKtx(path);
  };
  EXPECT_NO_THROW(read(bytes));
  EXPECT_THROW(read({bytes.begin(), bytes.begin() + 64}), RuntimeError);
  EXPECT_THROW(read({bytes.begin(), bytes.end() - 12}), RuntimeError);
  auto changed = bytes;
  changed[12] = 43; // VK_FORMAT_R8G8B8A8_SRGB
  EXPECT_THROW(read(changed), RuntimeError);
  changed = bytes;
  changed[20] += 4; // The width no longer matches the pixels.
  EXPECT_THROW(read(changed), RuntimeError);
  // A size that fits together but needs one gigabyte.
  changed = bytes;
  const auto put = [&](usize offset, u64 value, usize size) { std::memcpy(changed.data() + offset, &value, size); };
  put(20, 16'384, 4);
  put(24, 16'384, 4);
  put(96, 16'384ULL * 16'384 * 4, 8);
  EXPECT_THROW(read(changed), RuntimeError);
}

}
}
