#include "errors/RuntimeError.hpp"
#include "render/PixelImage.hpp"

#include <types/types.h>

#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace openhotline {
namespace {

const std::filesystem::path packed = std::filesystem::path(OPENHOTLINE_TEST_ROOMS).parent_path();
const std::filesystem::path source{OPENHOTLINE_TEST_RESOURCES};

template<typename T>
using Reference = std::unique_ptr<std::remove_pointer_t<T>, decltype([](T object) { CFRelease(object); })>;

PixelImage readPng(const std::filesystem::path& path) {
  const auto& name = path.native();
  const Reference<CFURLRef> url(CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const u8*>(name.data()),
                                                                        static_cast<CFIndex>(name.size()), false));
  const Reference<CGImageSourceRef> source(url ? CGImageSourceCreateWithURL(url.get(), nullptr) : nullptr);
  const Reference<CGImageRef> picture(source ? CGImageSourceCreateImageAtIndex(source.get(), 0, nullptr) : nullptr);
  if (!picture) throw RuntimeError("Could not read image: {}", path.string());

  const auto width = CGImageGetWidth(picture.get());
  const auto height = CGImageGetHeight(picture.get());
  PixelImage image{static_cast<u32>(width), static_cast<u32>(height), std::vector<u8>(width * height * 4)};
  const Reference<CGColorSpaceRef> space(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
  const Reference<CGContextRef> context(CGBitmapContextCreate(image.pixels.data(), width, height, 8, width * 4, space.get(),
                                                              static_cast<u32>(kCGImageAlphaPremultipliedLast)));
  if (!context) throw RuntimeError("Could not decode image: {}", path.string());
  CGContextSetBlendMode(context.get(), kCGBlendModeCopy);
  CGContextDrawImage(context.get(), CGRectMake(0, 0, static_cast<f64>(width), static_cast<f64>(height)), picture.get());
  return image;
}

class TextureTest : public testing::Test {
protected:
  void SetUp() override {
    if (!std::filesystem::is_directory(packed)) GTEST_SKIP() << "Missing game resources at " << packed;
  }
};

TEST_F(TextureTest, EveryPackedTextureHasThePixelsOfItsPng) {
  usize textures = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(packed)) {
    EXPECT_NE(entry.path().extension(), ".png");
    if (entry.path().extension() != ".ktx2") continue;
    auto png = source / entry.path().lexically_relative(packed);
    png.replace_extension(".png");
    SCOPED_TRACE(png.filename().string());
    const auto image = readImage(entry.path());
    const auto original = readPng(png);
    ASSERT_EQ(image.width, original.width);
    ASSERT_EQ(image.height, original.height);
    ASSERT_TRUE(image.pixels == original.pixels);
    ++textures;
  }
  EXPECT_GT(textures, 0U);
}

TEST_F(TextureTest, RejectsDamagedFiles) {
  std::ifstream file(packed / "tilesets/tlFloorTiles.ktx2", std::ios::binary);
  ASSERT_TRUE(file);
  const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  const auto path = std::filesystem::path(testing::TempDir()) / "damaged.ktx2";
  const auto read = [&](const std::string& content) {
    std::ofstream(path, std::ios::binary | std::ios::trunc) << content;
    return readImage(path);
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

}
}
