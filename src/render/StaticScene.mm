#include "StaticScene.hpp"
#include "Pipeline.hpp"
#include "SpriteQuads.hpp"
#include "TextureAtlas.hpp"
#include "errors/RuntimeError.hpp"
#import <ImageIO/ImageIO.h>
#include <vector>

namespace oh {

namespace {

constexpr auto imageLayout = kCGBitmapByteOrder32Little | static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst);

}

// Draws each scene into its layer of the target, all in one submission.
void renderScenes(std::span<const GmxScene> scenes, id<MTLTexture> target, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                  id<MTLRenderPipelineState> shadows) {
  id<MTLDevice> device = atlas.device();
  std::vector<SpriteVertex> vertices;
  for (const auto& scene : scenes) {
    for (const auto& draw : scene.draws) {
      appendSprite(vertices, draw, origin(scene.camera), size(scene.camera), atlas);
    }
  }
  id<MTLResidencySet> resources = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  if (!resources) throw RuntimeError("Could not create the residency set of a static scene");
  [resources addAllocation:target];
  id<MTLBuffer> buffer = nil;
  if (!vertices.empty()) {
    buffer = [device newBufferWithBytes:vertices.data() length:vertices.size() * sizeof(SpriteVertex)
                               options:MTLResourceStorageModeShared];
    if (!buffer) throw RuntimeError("Could not allocate the vertices of a static scene");
    [resources addAllocation:buffer];
    [atlas.arguments() setAddress:buffer.gpuAddress atIndex:0];
  }
  [resources commit];

  id<MTL4CommandAllocator> allocator = [device newCommandAllocator];
  id<MTL4CommandBuffer> commands = [device newCommandBuffer];
  id<MTLSharedEvent> finished = [device newSharedEvent];
  if (!allocator || !commands || !finished) throw RuntimeError("Could not create the submission of a static scene");

  [commands beginCommandBufferWithAllocator:allocator];
  [commands useResidencySet:resources];
  usize first = 0;
  for (usize layer = 0; layer < scenes.size(); ++layer) {
    const auto& scene = scenes[layer];
    auto* pass = [MTL4RenderPassDescriptor new];
    auto* attachment = pass.colorAttachments[0];
    attachment.texture = target;
    attachment.slice = layer;
    attachment.loadAction = MTLLoadActionClear;
    attachment.storeAction = MTLStoreActionStore;
    const auto clear = rgba(scene.clearColor);
    attachment.clearColor = MTLClearColorMake(clear.x, clear.y, clear.z, clear.w);
    id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw RuntimeError("Could not begin the pass of a static scene");
    [encoder setArgumentTable:atlas.arguments() atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    for (usize start = 0; start < scene.draws.size();) {
      const bool subtract = scene.draws[start].subtract;
      auto end = start + 1;
      while (end < scene.draws.size() && scene.draws[end].subtract == subtract) ++end;
      [encoder setRenderPipelineState:subtract ? shadows : sprites];
      [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:(first + start) * 6 vertexCount:(end - start) * 6];
      start = end;
    }
    first += scene.draws.size();
    [encoder endEncoding];
  }
  [commands endCommandBuffer];
  id<MTL4CommandBuffer> list[] = {commands};
  [atlas.queue() commit:list count:1];
  [atlas.queue() signalEvent:finished value:1];
  if (![finished waitUntilSignaledValue:1 timeoutMS:3000]) throw RuntimeError("Rendering of a static scene timed out");
}

id<MTLTexture> makeSceneTexture(id<MTLDevice> device, PixelRect camera, MTLTextureType type, usize layers) {
  auto* descriptor = [MTLTextureDescriptor new];
  descriptor.textureType = type;
  descriptor.pixelFormat = scenePixelFormat;
  descriptor.width = static_cast<NSUInteger>(camera.width);
  descriptor.height = static_cast<NSUInteger>(camera.height);
  descriptor.arrayLength = layers;
  descriptor.storageMode = MTLStorageModeShared;
  descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) throw RuntimeError("Could not allocate the texture of a static scene");
  texture.label = @"GMX logical frame";
  return texture;
}

id<MTLTexture> renderStaticScene(const GmxScene& scene, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                                 id<MTLRenderPipelineState> shadows) {
  id<MTLTexture> picture = makeSceneTexture(atlas.device(), scene.camera, MTLTextureType2D, 1);
  renderScenes({&scene, 1}, picture, atlas, sprites, shadows);
  return picture;
}

void writeScenePNG(id<MTLTexture> texture, const std::filesystem::path& output) {
  const auto width = texture.width;
  const auto height = texture.height;
  const auto stride = width * 4;
  std::vector<u8> pixels(stride * height);
  [texture getBytes:pixels.data() bytesPerRow:stride fromRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0];

  auto* url = [NSURL fileURLWithPath:@(output.c_str())];
  CGImageDestinationRef destination = CGImageDestinationCreateWithURL((__bridge CFURLRef)url, CFSTR("public.png"), 1, nullptr);
  if (!destination) throw RuntimeError("Could not open the PNG output: {}", output.string());
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGDataProviderRef provider = CGDataProviderCreateWithData(nullptr, pixels.data(), pixels.size(), nullptr);
  CGImageRef image = CGImageCreate(width, height, 8, 32, stride, space, imageLayout, provider,
                                    nullptr, false, kCGRenderingIntentDefault);
  bool saved = false;
  if (image) {
    CGImageDestinationAddImage(destination, image, nullptr);
    saved = CGImageDestinationFinalize(destination);
    CGImageRelease(image);
  }
  CFRelease(destination);
  CGDataProviderRelease(provider);
  CGColorSpaceRelease(space);
  if (!saved) throw RuntimeError("Could not save the GMX frame: {}", output.string());
}

}
