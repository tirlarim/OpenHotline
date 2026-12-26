#include "render/DizzinessRenderer.hpp"
#include "render/DarknessRenderer.hpp"
#include "render/GpuGate.hpp"
#include "render/Pipeline.hpp"
#include "render/SceneRenderer.hpp"
#include "render/StaticScene.hpp"
#include "render/TextureAtlas.hpp"
#include "render/TrailRenderer.hpp"
#include "render/RoomRenderer.hpp"
#include "scene/Hospital.hpp"
#include "scene/Mask.hpp"
#include "scene/Story.hpp"
#include "scene/Texts.hpp"
#include "scene/RoomSession.hpp"
#include <types/types.h>
#include <gtest/gtest.h>
#import <Metal/Metal.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <set>
#include <thread>
#include <vector>
#include <unistd.h>

namespace oh {
namespace {

const std::filesystem::path game = std::filesystem::path(OPENHOTLINE_TEST_ROOMS).parent_path();

// Draws small scenes on the GPU and reads their pixels.
class RenderTest : public testing::Test {
protected:
  void SetUp() override {
    if (!std::filesystem::is_directory(game)) GTEST_SKIP() << "Missing game resources at " << game;
    device = openDevice();
    if (!device || ![device supportsFamily:MTLGPUFamilyMetal4]) GTEST_SKIP() << "The tests need a GPU with Metal 4";
    auto* url = [NSURL fileURLWithPath:@((game.parent_path() / "OpenHotline.metallib").c_str())];
    id<MTLLibrary> library = [device newLibraryWithURL:url error:nil];
    id<MTL4Compiler> compiler = [device newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:nil];
    ASSERT_TRUE(library && compiler);
    darkness = makePipeline(compiler, library, @"darknessVertex", @"darknessFragment", BlendMode::Subtract);
    dizziness = makePipeline(compiler, library, @"dizzinessVertex", @"dizzinessFragment", BlendMode::Replace);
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
  id<MTLRenderPipelineState> darkness;
  id<MTLRenderPipelineState> dizziness;
  std::unique_ptr<TextureAtlas> atlas;
};

TEST_F(RenderTest, RectangleWithoutAnImageHasItsColor) {
  const std::array<i32, 4> orange{255, 128, 0, 255};
  EXPECT_EQ(pixel({.source = {0, 0, 16, 16}, .color = 0xff0080ff}, 3, 12), orange);
  EXPECT_EQ(pixel({.source = {0, 0, 1, 1}, .scale = {16, 16}, .color = 0xff0080ff}, 15, 0), orange);
  EXPECT_EQ(pixel({.texture = solidTexture, .source = {0, 0, 1, 1}, .scale = {16, 16}, .color = 0xff0080ff}, 0, 15), orange);
}

// The logo of the publisher is no pixel art.
TEST_F(RenderTest, SmoothPictureBlendsItsPixels) {
  const auto colors = [&](bool smooth) {
    std::set<std::array<i32, 4>> found;
    // The edge of a letter, eight times as large.
    for (NSUInteger x = 0; x < 16; ++x) found.insert(pixel({.texture = "sprDevolver_0", .source = {83, 60, 2, 2}, .scale = {8, 8}, .smooth = smooth}, x, 4));
    return found.size();
  };
  EXPECT_LE(colors(false), 2u);
  EXPECT_GT(colors(true), 4u);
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

// The club is half as bright as other rooms, and its lights give the brightness back.
TEST_F(RenderTest, DuskLeavesTheColorsOfTheLights) {
  constexpr NSUInteger size = 64;
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat width:size height:size mipmapped:NO];
  descriptor.usage = MTLTextureUsageRenderTarget;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> picture = [device newTextureWithDescriptor:descriptor];
  id<MTL4CommandQueue> queue = atlas->queue();
  id<MTLResidencySet> residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  [residency addAllocation:picture];
  [residency commit];
  DarknessRenderer dusk(device, darkness, Darkness::Dusk);
  id<MTL4CommandAllocator> allocator = [device newCommandAllocator];
  id<MTL4CommandBuffer> commands = [device newCommandBuffer];
  [commands beginCommandBufferWithAllocator:allocator];
  [commands useResidencySet:residency];
  auto* pass = [MTL4RenderPassDescriptor new];
  pass.colorAttachments[0].texture = picture;
  pass.colorAttachments[0].loadAction = MTLLoadActionClear;
  pass.colorAttachments[0].storeAction = MTLStoreActionStore;
  pass.colorAttachments[0].clearColor = MTLClearColorMake(1, 1, 1, 1);
  id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
  // A green circle with a bright edge, and a red beam that goes out at its far side.
  const std::array lights{ViewLight{.position = {48, 16}, .radius = 12, .color = {0, 0.5F, 0}, .person = false, .edge = {0, 1, 0}, .steady = true}};
  const std::array beams{ViewBeam{{glm::vec2(4, 48), glm::vec2(60, 36), glm::vec2(60, 60)}, {1, 0, 0}, {0, 0, 0}}};
  dusk.encode(encoder, lights, beams, glm::vec2(size), {0, 1});
  [encoder endEncoding];
  dusk.use(commands);
  [commands endCommandBuffer];
  id<MTLSharedEvent> finished = [device newSharedEvent];
  submit(queue, commands, finished, 1);
  ASSERT_TRUE([finished waitUntilSignaledValue:1 timeoutMS:3000]);

  const auto at = [&](NSUInteger x, NSUInteger y) {
    std::array<u8, 4> bytes{};
    [picture getBytes:bytes.data() bytesPerRow:4 fromRegion:MTLRegionMake2D(x, y, 1, 1) mipmapLevel:0];
    return std::array<i32, 3>{bytes[2], bytes[1], bytes[0]};
  };
  EXPECT_EQ(at(8, 8), (std::array{127, 127, 127})) << "Nothing shines here";
  EXPECT_NEAR(at(48, 16)[1], 194, 4);
  EXPECT_GT(at(58, 16)[1], 235) << "The edge of the circle is brighter than its middle";
  EXPECT_EQ(at(58, 16)[0], 127);
  EXPECT_EQ(at(62, 16)[1], 127);
  EXPECT_GT(at(8, 48)[0], 235);
  EXPECT_NEAR(at(32, 48)[0], 191, 6);
  EXPECT_LT(at(58, 48)[0], 135);
  EXPECT_EQ(at(32, 48)[2], 127);
  EXPECT_EQ(at(32, 62)[0], 127) << "The beam is narrow at its start";
}

// The patient sees a white half and a black half of the room. One ghost has moved to the right, so a strip has its color.
TEST_F(RenderTest, DizzinessShowsTheRoomInTwoColors) {
  constexpr NSUInteger size = 64;
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat width:size height:size mipmapped:NO];
  descriptor.usage = MTLTextureUsageRenderTarget;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> picture = [device newTextureWithDescriptor:descriptor];
  id<MTL4CommandQueue> queue = atlas->queue();
  id<MTLResidencySet> residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  [residency addAllocation:picture];
  [residency commit];
  DizzinessRenderer renderer(device, dizziness);
  id<MTL4CommandAllocator> allocator = [device newCommandAllocator];
  id<MTL4CommandBuffer> commands = [device newCommandBuffer];
  [commands beginCommandBufferWithAllocator:allocator];
  [commands useResidencySet:residency];
  const auto begin = [&](id<MTLTexture> target) {
    auto* pass = [MTL4RenderPassDescriptor new];
    pass.colorAttachments[0].texture = target;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
    return [commands renderCommandEncoderWithDescriptor:pass];
  };
  SceneRenderer room(*atlas, sprites, shadows);
  id<MTL4RenderCommandEncoder> encoder = begin(renderer.picture({size, size}, 0));
  room.encode(encoder, {{0, 0, size, size}, 0xff000000, {{.source = {0, 0, 32, 64}}}, {}}, {0, 1});
  [encoder endEncoding];
  encoder = begin(picture);
  renderer.encode(encoder, {.ghosts = {DizzyView::Ghost{{16, 0}, {1, 0, 0}}, DizzyView::Ghost{{0, 0}, {0, 1, 1}}}, .dizziness = 1}, glm::vec2(size), 0);
  [encoder endEncoding];
  room.use(commands);
  renderer.use(commands);
  [commands endCommandBuffer];
  id<MTLSharedEvent> finished = [device newSharedEvent];
  submit(queue, commands, finished, 1);
  ASSERT_TRUE([finished waitUntilSignaledValue:1 timeoutMS:3000]);

  const auto at = [&](NSUInteger x, NSUInteger y) {
    std::array<u8, 4> bytes{};
    [picture getBytes:bytes.data() bytesPerRow:4 fromRegion:MTLRegionMake2D(x, y, 1, 1) mipmapLevel:0];
    return std::array<i32, 3>{bytes[2], bytes[1], bytes[0]};
  };
  EXPECT_GT(at(24, 32)[1], 250) << "Both ghosts together are white";
  const auto strip = at(40, 32);
  EXPECT_GT(strip[0], strip[1] + 80) << "Only the red ghost is here";
  EXPECT_EQ(strip[1], strip[2]);
  EXPECT_GT(at(63, 63)[1], at(52, 32)[1] + 40) << "The edge of the picture glows";
}

// Nothing but red light is left for Oscar, also on the interface. Only a banner keeps its colors.
TEST_F(RenderTest, OscarSeesOnlyRed) {
  constexpr NSUInteger width = 480;
  constexpr NSUInteger height = 270;
  loadTexts(game, "en");
  const auto room = loadRoom(std::filesystem::path(OPENHOTLINE_TEST_ROOMS) / "rmBossClubFloor2.room");
  RoomRenderer renderer(room, *atlas, sprites, shadows, darkness);
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat width:width height:height mipmapped:NO];
  descriptor.usage = MTLTextureUsageRenderTarget;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> picture = [device newTextureWithDescriptor:descriptor];
  id<MTLResidencySet> residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  [residency addAllocation:picture];
  [residency commit];
  struct Light {
    i32 red = 0;
    i32 other = 0;
  };
  const auto brightest = [&](const RoomSession& player, u64 step) {
    id<MTL4CommandAllocator> allocator = [device newCommandAllocator];
    id<MTL4CommandBuffer> commands = [device newCommandBuffer];
    [commands beginCommandBufferWithAllocator:allocator];
    [commands useResidencySet:residency];
    auto* pass = [MTL4RenderPassDescriptor new];
    pass.colorAttachments[0].texture = picture;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    renderer.encode(encoder, player, false, {width, height}, glm::vec2(40, 0), 0, {0, step});
    [encoder endEncoding];
    renderer.use(commands);
    [commands endCommandBuffer];
    id<MTLSharedEvent> finished = [device newSharedEvent];
    submit(atlas->queue(), commands, finished, 1);
    EXPECT_TRUE([finished waitUntilSignaledValue:1 timeoutMS:3000]);
    std::vector<std::array<u8, 4>> pixels(width * height);
    [picture getBytes:pixels.data() bytesPerRow:width * 4 fromRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0];
    Light light;
    for (const auto& pixel : pixels) {
      light.red = std::max<i32>(light.red, pixel[2]);
      light.other = std::max<i32>(light.other, std::max(pixel[0], pixel[1]));
    }
    return light;
  };
  auto state = RoomSession(room, room.spawn).state();
  for (usize index = 1; index < state.enemies.size(); ++index) state.enemies[index].active = false;
  RoomSession player(room, room.spawn, std::move(state));
  player.wearMask(oscarMask);
  for (i32 tick = 0; tick < 90; ++tick) player.step({});
  const auto dark = brightest(player, 1);
  EXPECT_GT(dark.red, 60);
  EXPECT_LE(dark.other, 8);

  RoomSession clear(room, room.spawn, player.state());
  clear.wearMask(oscarMask);
  clear.completeMission();
  for (i32 tick = 0; tick < 45; ++tick) clear.step({});
  ASSERT_FALSE(clear.hud().bannerText().empty());
  EXPECT_GT(brightest(clear, 2).other, 150) << "The banner is yellow";

  player.wearMask(richardMask);
  player.step({});
  EXPECT_GT(brightest(player, 3).other, 150);
}

// Without a crosshair nothing follows the darkness but the vignette. It reads the atlas, so it must not keep the arguments
// of the darkness, which have no texture. The GPU hangs on that now and then. The validation of Metal stops the test every time.
TEST_F(RenderTest, VignetteOfADarkRoomNeedsNoInterface) {
  constexpr NSUInteger width = 480;
  constexpr NSUInteger height = 270;
  loadTexts(game, "en");
  const auto room = loadRoom(std::filesystem::path(OPENHOTLINE_TEST_ROOMS) / "rmTutorial.room");
  ASSERT_FALSE(room.lights.empty());
  RoomSession player(room, room.spawn);
  const auto showsInterface = [&] {
    std::vector<SpriteDraw> draws;
    player.appendPopupDraws(draws);
    player.appendHudDraws(draws, {width, height}, std::nullopt);
    return !draws.empty();
  };
  for (i32 tick = 0; tick < 600 && showsInterface(); ++tick) player.step({});
  ASSERT_FALSE(showsInterface());

  RoomRenderer renderer(room, *atlas, sprites, shadows, darkness);
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat width:width height:height mipmapped:NO];
  descriptor.usage = MTLTextureUsageRenderTarget;
  id<MTLTexture> picture = [device newTextureWithDescriptor:descriptor];
  id<MTL4CommandBuffer> commands = [device newCommandBuffer];
  [commands beginCommandBufferWithAllocator:[device newCommandAllocator]];
  auto* pass = [MTL4RenderPassDescriptor new];
  pass.colorAttachments[0].texture = picture;
  pass.colorAttachments[0].loadAction = MTLLoadActionClear;
  pass.colorAttachments[0].storeAction = MTLStoreActionStore;
  id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
  // The validation checks each draw while it is encoded, so the frame does not need to reach the GPU.
  renderer.encode(encoder, player, false, {width, height}, std::nullopt, 0, {0, 1});
  [encoder endEncoding];
  [commands endCommandBuffer];
}

// A window can change its size while the credits run.
TEST_F(RenderTest, TrailSurvivesAnotherSize) {
  NSError* error = nil;
  auto* url = [NSURL fileURLWithPath:@((game.parent_path() / "OpenHotline.metallib").c_str())];
  id<MTLLibrary> library = [device newLibraryWithURL:url error:&error];
  id<MTL4Compiler> compiler = [device newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:&error];
  TrailRenderer renderer(*atlas, sprites, makePipeline(compiler, library, @"trailVertex", @"trailFragment", BlendMode::StraightAlpha),
                         makePipeline(compiler, library, @"trailVertex", @"trailFragment", BlendMode::StraightAdditive));
  id<MTL4CommandBuffer> commands = [device newCommandBuffer];
  id<MTL4CommandAllocator> allocator = [device newCommandAllocator];
  id<MTLSharedEvent> finished = [device newSharedEvent];
  constexpr PixelRect camera{0, 0, 16, 16};
  id<MTLTexture> target = makeSceneTexture(device, camera, MTLTextureType2D, 1);
  auto* residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&error];
  [residency addAllocation:target];
  [residency commit];
  u64 step = 0;
  // Returns how bright the middle of the trail is.
  const auto play = [&](glm::ivec2 size, bool paints) {
    ++step;
    [allocator reset];
    [commands beginCommandBufferWithAllocator:allocator];
    PictureTrail trail{.size = size, .draws = {}, .step = step};
    if (paints) trail.draws.push_back({.source = {0, 0, 1, 1}, .scale = glm::vec2(size)});
    renderer.advance(commands, trail, static_cast<usize>(step % maxFramesInFlight));
    auto* pass = [MTL4RenderPassDescriptor new];
    pass.colorAttachments[0].texture = target;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    renderer.encode(encoder, trail, {16, 16}, static_cast<usize>(step % maxFramesInFlight));
    [encoder endEncoding];
    [commands useResidencySet:residency];
    renderer.use(commands);
    [commands endCommandBuffer];
    submit(atlas->queue(), commands, finished, step);
    EXPECT_TRUE([finished waitUntilSignaledValue:step timeoutMS:2000]);
    std::array<u8, 4> bytes{};
    [target getBytes:bytes.data() bytesPerRow:4 fromRegion:MTLRegionMake2D(8, 8, 1, 1) mipmapLevel:0];
    return static_cast<i32>(bytes[0]);
  };
  const auto bright = play({48, 27}, true);
  EXPECT_GT(bright, 200);
  for (const glm::ivec2 size : {glm::ivec2(48, 27), glm::ivec2(48, 31), glm::ivec2(64, 27), glm::ivec2(64, 27)}) {
    EXPECT_GT(play(size, false), 200) << "The trail must not begin again";
  }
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

// The end of the program waits for this, see GpuGate.hpp.
TEST(GpuGateTest, EndWaitsForThreadsInTheKernel) {
  using namespace std::chrono_literals;
  using Clock = std::chrono::steady_clock;
  std::array<i32, 2> pipe{};
  ASSERT_EQ(::pipe(pipe.data()), 0);
  std::atomic<bool> stop = false;
  std::atomic<u32> sum = 0;
  std::thread sleeper([&] {
    char byte = 0;
    static_cast<void>(::read(pipe[0], &byte, 1));
  });
  std::thread computer([&] {
    while (!stop) ++sum;
  });
  EXPECT_TRUE(waitUntilOthersLeftTheKernel(5s)) << "Neither a sleeping nor a computing thread is in the way";

  const auto start = Clock::now();
  std::thread caller([&] {
    while (Clock::now() - start < 300ms) {
      for (i32 call = 0; call < 100; ++call) static_cast<void>(::getppid());
    }
  });
  EXPECT_TRUE(waitUntilOthersLeftTheKernel(5s));
  EXPECT_GE(Clock::now() - start, 290ms);
  caller.join();

  std::thread guest([&] {
    while (!stop) static_cast<void>(::getppid());
  });
  EXPECT_FALSE(waitUntilOthersLeftTheKernel(200ms)) << "The wait has an end";
  stop = true;
  static_cast<void>(::write(pipe[1], "x", 1));
  for (auto* thread : {&sleeper, &computer, &guest}) thread->join();
  ::close(pipe[0]);
  ::close(pipe[1]);
}

// With more work than cores, a thread can stand in the kernel for long without getting on.
TEST(GpuGateTest, EndSeesAThreadThatWaitsForACore) {
  using namespace std::chrono_literals;
  std::atomic<bool> stop = false;
  std::atomic<u32> sum = 0;
  std::vector<std::thread> threads;
  threads.emplace_back([&] {
    while (!stop) static_cast<void>(::getppid());
  });
  for (u32 index = 0; index < 6 * std::max(2u, std::thread::hardware_concurrency()); ++index) {
    threads.emplace_back([&] {
      while (!stop) ++sum;
    });
  }
  std::this_thread::sleep_for(50ms);
  for (i32 round = 0; round < 3; ++round) EXPECT_FALSE(waitUntilOthersLeftTheKernel(150ms));
  stop = true;
  for (auto& thread : threads) thread.join();
  EXPECT_TRUE(waitUntilOthersLeftTheKernel(5s));
}

}
}
