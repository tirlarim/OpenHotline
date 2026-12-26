#include "TrailRenderer.hpp"
#include "FrameVertices.hpp"
#include "Pipeline.hpp"
#include "SpriteQuads.hpp"
#include "TextureAtlas.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/GmxScene.hpp"
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <vector>

namespace oh {

struct TrailRenderer::Resources {
  // Constants must start at a multiple of 256 bytes. Each frame has one for each pass over the two pictures and one for the scene.
  static constexpr usize stride = (sizeof(TrailUniforms) + 255) / 256 * 256;
  static constexpr usize passes = 3;

  const TextureAtlas& atlas;
  id<MTLRenderPipelineState> sprites;
  id<MTLRenderPipelineState> straight;
  id<MTLRenderPipelineState> additive;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  FrameVertices vertices;
  std::vector<SpriteVertex> frame;
  // The picture, and the copy of it that it is drawn from.
  std::array<id<MTLTexture>, 2> pictures;
  std::array<id<MTL4ArgumentTable>, 2> arguments;
  // Pictures of another size that the frame in each slot may still read.
  std::array<std::vector<id<MTLTexture>>, maxFramesInFlight> retired;
  std::optional<u64> step;

  // Replaces one of the pictures with an empty one of this size.
  void createPicture(usize index, glm::ivec2 size, usize slot) {
    auto* descriptor = [MTLTextureDescriptor new];
    descriptor.textureType = MTLTextureType2DArray;
    descriptor.pixelFormat = scenePixelFormat;
    descriptor.width = static_cast<NSUInteger>(size.x);
    descriptor.height = static_cast<NSUInteger>(size.y);
    descriptor.storageMode = MTLStorageModePrivate;
    descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
    id<MTLTexture> picture = [atlas.device() newTextureWithDescriptor:descriptor];
    if (!picture) throw RuntimeError("Could not allocate a picture trail");
    if (pictures[index]) retired[slot].push_back(pictures[index]);
    [residency addAllocation:picture];
    [residency commit];
    pictures[index] = picture;
    arguments[index] = makeSpriteArguments(atlas.device(), picture);
  }

  // The GPU has finished the last frame of this slot.
  void release(usize slot) {
    if (retired[slot].empty()) return;
    for (id<MTLTexture> picture : retired[slot]) [residency removeAllocation:picture];
    [residency commit];
    retired[slot].clear();
  }
};

TrailRenderer::TrailRenderer(const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> straight, id<MTLRenderPipelineState> additive)
    : resources_(new Resources{.atlas = atlas, .sprites = sprites, .straight = straight, .additive = additive}) {
  auto& state = *resources_;
  id<MTLDevice> device = atlas.device();
  state.uniforms = [device newBufferWithLength:maxFramesInFlight * Resources::passes * Resources::stride options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  if (!state.uniforms || !state.residency) throw RuntimeError("Could not allocate the resources of a picture trail");
  state.vertices = FrameVertices(device, state.residency);
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
}

TrailRenderer::~TrailRenderer() = default;

void TrailRenderer::use(id<MTL4CommandBuffer> commands) const {
  [commands useResidencySet:resources_->residency];
}

void TrailRenderer::advance(id<MTL4CommandBuffer> commands, const PictureTrail& trail, usize slot) {
  auto& state = *resources_;
  state.release(slot);
  const bool first = !state.pictures[0];
  if (!first && state.step == trail.step) return;
  state.step = trail.step;
  // After a change of the window, the old picture stretches into the new size and then goes on from there.
  const auto width = static_cast<NSUInteger>(trail.size.x);
  const auto height = static_cast<NSUInteger>(trail.size.y);
  const bool resized = first || state.pictures[0].width != width || state.pictures[0].height != height;
  if (resized) state.createPicture(1, trail.size, slot);

  const auto begin = [&](usize target, MTLLoadAction load, f64 alpha) {
    auto* pass = [MTL4RenderPassDescriptor new];
    auto* color = pass.colorAttachments[0];
    color.texture = state.pictures[target];
    color.loadAction = load;
    color.storeAction = MTLStoreActionStore;
    color.clearColor = MTLClearColorMake(0, 0, 0, alpha);
    id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw RuntimeError("Could not encode a picture trail");
    // Metal 4 does not track that this pass reads what the one before has drawn.
    [encoder barrierAfterQueueStages:MTLStageFragment beforeStages:MTLStageFragment visibilityOptions:MTL4VisibilityOptionDevice];
    return encoder;
  };
  const auto size = glm::vec2(trail.size);
  const auto draw = [&](id<MTL4RenderCommandEncoder> encoder, usize source, id<MTLRenderPipelineState> pipeline, usize pass, f32 scale, f32 alpha) {
    const TrailUniforms uniforms{{1, 1, 1, alpha}, {size.x, size.y}, scale, 0};
    const auto offset = (slot * Resources::passes + pass) * Resources::stride;
    std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
    [state.arguments[source] setAddress:state.uniforms.gpuAddress + offset atIndex:0];
    [encoder setRenderPipelineState:pipeline];
    [encoder setArgumentTable:state.arguments[source] atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
  };

  // The copy keeps what the picture does not cover.
  id<MTL4RenderCommandEncoder> copy = begin(1, resized ? MTLLoadActionClear : MTLLoadActionLoad, 0);
  if (!first) draw(copy, 0, state.straight, 0, 1, 0.998F);
  [copy endEncoding];
  if (resized) state.createPicture(0, trail.size, slot);

  id<MTL4RenderCommandEncoder> next = begin(0, MTLLoadActionClear, 0.1);
  state.frame.clear();
  for (const auto& sprite : trail.draws) appendSprite(state.frame, sprite, {0, 0}, size, state.atlas);
  if (!state.frame.empty()) {
    [state.atlas.arguments() setAddress:state.vertices.upload(state.frame, slot) atIndex:0];
    [next setRenderPipelineState:state.sprites];
    [next setArgumentTable:state.atlas.arguments() atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [next drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:state.frame.size()];
  }
  draw(next, 1, state.additive, 1, 1.02F, 1);
  [next endEncoding];
}

void TrailRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const PictureTrail& trail, glm::vec2 viewSize, usize slot) {
  auto& state = *resources_;
  if (!state.pictures[0]) return;
  // A turned picture has to be a little larger, or its corners would leave the edges of the view empty.
  const auto angle = glm::radians(trail.angle);
  const auto shape = std::max(viewSize.x / viewSize.y, viewSize.y / viewSize.x);
  const auto cover = std::cos(angle) + std::abs(std::sin(angle)) * shape;
  const TrailUniforms uniforms{rgba(trail.color), {viewSize.x, viewSize.y}, cover, angle};
  const auto offset = (slot * Resources::passes + 2) * Resources::stride;
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments[0] setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  [encoder barrierAfterQueueStages:MTLStageFragment beforeStages:MTLStageFragment visibilityOptions:MTL4VisibilityOptionDevice];
  [encoder setRenderPipelineState:state.additive];
  [encoder setArgumentTable:state.arguments[0] atStages:MTLRenderStageVertex | MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
}

}
