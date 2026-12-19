#include "render/StaticRenderer.hpp"
#include "render/TextureAtlas.hpp"

#include <types/types.h>

#include <gtest/gtest.h>

#import <Metal/Metal.h>

#include <array>
#include <filesystem>

namespace openhotline {
namespace {

const std::filesystem::path game = std::filesystem::path(OPENHOTLINE_TEST_ROOMS).parent_path();

// Draws small scenes on the GPU and reads their pixels.
class RenderTest : public testing::Test {
protected:
  void SetUp() override {
    if (!std::filesystem::is_directory(game)) GTEST_SKIP() << "Missing game resources at " << game;
    device = MTLCreateSystemDefaultDevice();
    if (!device || ![device supportsFamily:MTLGPUFamilyMetal4]) GTEST_SKIP() << "The tests need a GPU with Metal 4";
    auto* url = [NSURL fileURLWithPath:@((game.parent_path() / "OpenHotline.metallib").c_str())];
    id<MTLLibrary> library = [device newLibraryWithURL:url error:nil];
    id<MTL4Compiler> compiler = [device newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:nil];
    ASSERT_TRUE(library && compiler);
    sprites = makePipeline(compiler, library, @"staticSpriteVertex", @"staticSpriteFragment", BlendMode::PremultipliedAlpha);
    shadows = makePipeline(compiler, library, @"staticSpriteVertex", @"staticShadowFragment", BlendMode::Subtract);
    atlas = std::make_unique<TextureAtlas>(device, [device newMTL4CommandQueue], game);
  }

  // Returns red, green, blue and alpha of a pixel in a scene of 16 by 16 pixels.
  std::array<i32, 4> pixel(SpriteDraw draw, NSUInteger x, NSUInteger y) const {
    id<MTLTexture> picture = renderStaticScene({{0, 0, 16, 16}, 0, {std::move(draw)}, {}}, *atlas, sprites, shadows);
    std::array<u8, 4> bytes{};
    [picture getBytes:bytes.data() bytesPerRow:4 fromRegion:MTLRegionMake2D(x, y, 1, 1) mipmapLevel:0];
    return {bytes[2], bytes[1], bytes[0], bytes[3]};
  }

  id<MTLDevice> device;
  id<MTLRenderPipelineState> sprites;
  id<MTLRenderPipelineState> shadows;
  std::unique_ptr<TextureAtlas> atlas;
};

TEST_F(RenderTest, RectangleWithoutAnImageHasItsColor) {
  const std::array<i32, 4> orange{255, 128, 0, 255};
  EXPECT_EQ(pixel({.source = {0, 0, 16, 16}, .color = 0xff0080ff}, 3, 12), orange);
  EXPECT_EQ(pixel({.source = {0, 0, 1, 1}, .scale = {16, 16}, .color = 0xff0080ff}, 15, 0), orange);
  EXPECT_EQ(pixel({.texture = solidTexture, .source = {0, 0, 1, 1}, .scale = {16, 16}, .color = 0xff0080ff}, 0, 15), orange);
}

TEST_F(RenderTest, GradientBlendsAcrossARectangleWithoutAnImage) {
  const SpriteDraw draw{.source = {0, 0, 1, 1}, .scale = {16, 16}, .color = 0xff000000, .gradient = Gradient{0xff0000ff, false}};
  EXPECT_LT(pixel(draw, 8, 0)[0], 16);
  EXPECT_NEAR(pixel(draw, 8, 8)[0], 135, 3);
  EXPECT_GT(pixel(draw, 8, 15)[0], 240);
}

// The smooth edge of a letter lets the black outline of the surface through. Its inside stays as it is.
TEST_F(RenderTest, LayerOfASurfaceHasADarkEdge) {
  i32 edges = 0;
  for (NSUInteger x = 0; x < 16; ++x) {
    SpriteDraw letter{.texture = "fntUnlock", .source = {333, 50, 16, 16}};
    const auto plain = pixel(letter, x, 8);
    letter.surface = true;
    const auto layer = pixel(letter, x, 8);
    if (plain[3] == 0 || plain[3] == 255) {
      EXPECT_EQ(layer, plain);
      continue;
    }
    EXPECT_LE(layer[0], plain[0]);
    edges += layer[0] < plain[0];
    EXPECT_GE(layer[3], plain[3]) << "It hides more of what is behind it than it paints";
  }
  EXPECT_GT(edges, 0);
}

// The atlas has no transparent edges, so the sprite must keep its place and its origin.
TEST_F(RenderTest, SpriteKeepsItsTransparentEdges) {
  const auto& image = atlas->image("sprWeapons_27");
  ASSERT_GT(image.offset.x, 0);
  ASSERT_GT(image.offset.y, 0);
  const SpriteDraw draw{.texture = "sprWeapons_27", .position = {-image.offset.x + 4, -image.offset.y + 4}, .white = true};
  EXPECT_EQ(pixel(draw, 3, 3)[3], 0);
  i32 covered = 0;
  for (NSUInteger x = 4; x < 4 + static_cast<NSUInteger>(image.place.width); ++x) covered += pixel(draw, x, 4)[3] > 0;
  EXPECT_GT(covered, 0) << "The first visible row starts at the offset of the image";
}

}
}
