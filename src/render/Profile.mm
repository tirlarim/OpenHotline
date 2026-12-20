#include "Profile.hpp"

#include "StaticRenderer.hpp"
#include "TextureAtlas.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/WalkRun.hpp"

#include <logger/Logger.hpp>
#include <types/types.h>

#include <algorithm>
#include <chrono>
#include <concepts>

namespace oh {
namespace {

using Clock = std::chrono::steady_clock;

constexpr i32 profiledFrames = 300;
// The first window of the game on a Retina display.
constexpr NSUInteger frameWidth = 2'880;
constexpr NSUInteger frameHeight = 1'620;

// Returns the milliseconds since the start and moves the start to now.
f64 lap(Clock::time_point& start) {
  const auto now = Clock::now();
  return std::chrono::duration<f64, std::milli>(now - std::exchange(start, now)).count();
}

struct Cost {
  f64 total = 0;
  f64 worst = 0;
  i32 frames = 0;

  void add(f64 milliseconds) {
    total += milliseconds;
    worst = std::max(worst, milliseconds);
    ++frames;
  }
  f64 average() const { return frames ? total / frames : 0; }
};

// Submits frames one at a time and measures each on the GPU.
class FrameTarget {
public:
  FrameTarget(id<MTLDevice> device, id<MTL4CommandQueue> queue)
      : queue_(queue), allocator_([device newCommandAllocator]), commands_([device newCommandBuffer]),
        residency_([device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil]) {
    auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat
        width:frameWidth height:frameHeight mipmapped:NO];
    descriptor.storageMode = MTLStorageModePrivate;
    descriptor.usage = MTLTextureUsageRenderTarget;
    target_ = [device newTextureWithDescriptor:descriptor];
    if (!allocator_ || !commands_ || !residency_ || !target_) throw RuntimeError("Could not allocate the profiled frame");
    [residency_ addAllocation:target_];
    [residency_ commit];
    [queue addResidencySet:residency_];
  }

  // Returns the milliseconds on the GPU.
  template<std::invocable<id<MTL4RenderCommandEncoder>> Encode>
  f64 render(Encode encode) {
    [allocator_ reset];
    [commands_ beginCommandBufferWithAllocator:allocator_];
    auto* pass = [MTL4RenderPassDescriptor new];
    pass.colorAttachments[0].texture = target_;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTL4RenderCommandEncoder> encoder = [commands_ renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw RuntimeError("Could not encode the profiled frame");
    encode(encoder);
    [encoder endEncoding];
    [commands_ endCommandBuffer];

    __block f64 milliseconds = 0;
    auto finished = dispatch_semaphore_create(0);
    auto* options = [MTL4CommitOptions new];
    [options addFeedbackHandler:^(id<MTL4CommitFeedback> feedback) {
      milliseconds = (feedback.GPUEndTime - feedback.GPUStartTime) * 1'000;
      dispatch_semaphore_signal(finished);
    }];
    id<MTL4CommandBuffer> list[] = {commands_};
    [queue_ commit:list count:1 options:options];
    if (dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, 3 * static_cast<i64>(NSEC_PER_SEC)))) {
      throw RuntimeError("The profiled frame timed out");
    }
    return milliseconds;
  }

private:
  id<MTL4CommandQueue> queue_;
  id<MTL4CommandAllocator> allocator_;
  id<MTL4CommandBuffer> commands_;
  id<MTLResidencySet> residency_;
  id<MTLTexture> target_;
};

}

void profileRooms(const std::filesystem::path& rooms, std::span<const RoomId> order, id<MTLLibrary> shaders) {
  id<MTLDevice> device = shaders.device;
  id<MTL4CommandQueue> queue = [device newMTL4CommandQueue];
  id<MTL4Compiler> compiler = [device newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:nil];
  if (!queue || !compiler) throw RuntimeError("Could not start Metal 4 for the profile");
  const auto sprites = makePipeline(compiler, shaders, @"staticSpriteVertex", @"staticSpriteFragment", BlendMode::PremultipliedAlpha);
  const auto shadows = makePipeline(compiler, shaders, @"staticSpriteVertex", @"staticShadowFragment", BlendMode::Subtract);
  const auto darkness = makePipeline(compiler, shaders, @"darknessVertex", @"darknessFragment", BlendMode::Subtract);
  auto loading = Clock::now();
  const TextureAtlas atlas(device, queue, rooms.parent_path());
  const auto loaded = lap(loading);
  FrameTarget target(device, queue);

  tlr::Logger::info("Up to {} frames of {}x{} per room on {}. All times are in milliseconds.", profiledFrames, frameWidth, frameHeight,
                    device.name.UTF8String);
  tlr::Logger::info("Atlas at the start: {:.1f}", loaded);
  tlr::Logger::info("{:<20}{:>8}{:>10}{:>8} |{:>8}{:>8}{:>8}{:>8}{:>8}", "room", "data", "pictures", "load", "frames", "step", "encode", "worst", "GPU");
  for (const auto place : order) {
    @autoreleasepool {
      auto start = Clock::now();
      WalkRun run(roomPath(rooms, place));
      const auto data = lap(start);
      WalkRenderer renderer(run.room(), atlas, sprites, shadows, darkness);
      const auto pictures = lap(start);

      // The player walks, turns and attacks, so doors, enemies and effects take part.
      run.setInvulnerable(true);
      const auto view = glm::vec2(run.room().view.width, run.room().view.height);
      Cost step;
      Cost encode;
      Cost processor;
      Cost gpu;
      for (i32 frame = 0; frame < profiledFrames; ++frame) {
        @autoreleasepool {
          const auto angle = static_cast<f32>(frame) * 0.05F;
          const auto look = glm::vec2(std::cos(angle), std::sin(angle)) * 80.0F;
          start = Clock::now();
          const bool left = run.step({.movement = {frame / 60 % 2 ? 1.0F : -1.0F, frame / 90 % 2 ? 1.0F : -1.0F}, .look = look, .attackPressed = frame % 30 == 0});
          // The renderer holds only the pictures of this room, and the next one has a row of its own.
          if (left) break;
          const auto stepped = lap(start);
          f64 encoded = 0;
          gpu.add(target.render([&](id<MTL4RenderCommandEncoder> encoder) {
            auto begin = Clock::now();
            renderer.encode(encoder, run.view(1, look), false, view, look, 0, {0, static_cast<u64>(frame)});
            encoded = lap(begin);
          }));
          step.add(stepped);
          encode.add(encoded);
          processor.add(stepped + encoded);
        }
      }
      tlr::Logger::info("{:<20}{:>8.1f}{:>10.1f}{:>8.1f} |{:>8}{:>8.3f}{:>8.3f}{:>8.3f}{:>8.3f}", roomName(place), data, pictures, data + pictures,
                        step.frames, step.average(), encode.average(), processor.worst, gpu.average());
    }
  }
}

}
