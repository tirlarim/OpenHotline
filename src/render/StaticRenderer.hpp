#pragma once

#include "FramesInFlight.hpp"
#include "scene/GmxScene.hpp"

#include <types/types.h>

#import <Metal/Metal.h>

#include <memory>

namespace openhotline {

class WalkSession;
struct WalkRoom;

inline constexpr auto scenePixelFormat = MTLPixelFormatBGRA8Unorm;

enum class BlendMode { Replace, PremultipliedAlpha, Subtract, SubtractAfterFade };

id<MTLRenderPipelineState> makePipeline(id<MTL4Compiler> compiler, id<MTLLibrary> library,
                                        NSString* vertex, NSString* fragment, BlendMode blend);
id<MTLTexture> renderStaticScene(const GmxScene& scene, id<MTLDevice> device,
                                  id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> spritePipeline,
                                  id<MTLRenderPipelineState> shadowPipeline);
void writeScenePNG(id<MTLTexture> texture, const std::filesystem::path& output);

// The encode functions take a frame slot below maxFramesInFlight. The caller first waits until the GPU
// has finished the last frame of that slot. Destroying a renderer requires that all frames are finished.
class ScanlineRenderer {
public:
  ScanlineRenderer(const ScanlineArt& art, id<MTLDevice> device, id<MTL4CommandQueue> queue,
                   id<MTLRenderPipelineState> pipeline);
  ~ScanlineRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, f32 fade, usize slot);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

class ResultsRenderer {
public:
  ResultsRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue,
                  id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows);
  ~ResultsRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, const GmxScene& scene, usize slot);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

class WalkRenderer {
public:
  WalkRenderer(const WalkRoom& room, id<MTLDevice> device, id<MTL4CommandQueue> queue,
               id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows);
  ~WalkRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, const WalkSession& player, bool leaving, usize slot);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
