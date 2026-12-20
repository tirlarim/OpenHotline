#include "DizzinessRenderer.hpp"
#include "FramesInFlight.hpp"
#include "Pipeline.hpp"
#include "ShaderTypes.h"
#include "errors/RuntimeError.hpp"
#include "scene/DizzyView.hpp"
#include <algorithm>
#include <array>
#include <cstring>

namespace oh {

struct DizzinessRenderer::Resources {
  static constexpr usize stride = 256;
  static_assert(sizeof(DizzinessUniforms) <= stride);

  id<MTLDevice> device;
  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  // A frame in flight must not lose its picture to the next one.
  std::array<id<MTLTexture>, maxFramesInFlight> pictures;
  id<MTL4ArgumentTable> arguments;
};

DizzinessRenderer::DizzinessRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  state.device = device;
  state.queue = queue;
  state.pipeline = pipeline;
  state.uniforms = [device newBufferWithLength:maxFramesInFlight * Resources::stride options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxTextureBindCount = 1;
  descriptor.maxBufferBindCount = 1;
  state.arguments = [device newArgumentTableWithDescriptor:descriptor error:nil];
  if (!state.uniforms || !state.residency || !state.arguments) throw RuntimeError("Could not bind the picture of a dizzy player");
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [queue addResidencySet:state.residency];
}

DizzinessRenderer::~DizzinessRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

id<MTLTexture> DizzinessRenderer::picture(glm::uvec2 size, usize slot) {
  auto& state = *resources_;
  auto& picture = state.pictures.at(slot);
  if (picture && picture.width == size.x && picture.height == size.y) return picture;
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat
      width:size.x height:size.y mipmapped:NO];
  descriptor.storageMode = MTLStorageModePrivate;
  descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
  id<MTLTexture> next = [state.device newTextureWithDescriptor:descriptor];
  if (!next) throw RuntimeError("Could not allocate the picture of a dizzy player");
  next.label = @"Dizzy room";
  if (picture) [state.residency removeAllocation:picture];
  [state.residency addAllocation:next];
  [state.residency commit];
  picture = next;
  return picture;
}

void DizzinessRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const DizzyView& look, glm::vec2 view, usize slot) {
  auto& state = *resources_;
  const auto offset = slot * Resources::stride;
  DizzinessUniforms uniforms{};
  static_assert(std::tuple_size_v<decltype(DizzyView::ghosts)> == dizzinessGhosts);
  for (usize index = 0; index < look.ghosts.size(); ++index) {
    const auto& ghost = look.ghosts[index];
    uniforms.colors[index] = {ghost.color.r, ghost.color.g, ghost.color.b, 1};
    uniforms.offsets[index] = {ghost.offset.x / view.x, ghost.offset.y / view.y};
  }
  uniforms.strength = std::min(0.5F, look.dizziness * 0.4F);
  uniforms.glow = look.dizziness * 0.5F;
  uniforms.glowRadius = 0.75F;
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  [state.arguments setTexture:state.pictures.at(slot).gpuResourceID atIndex:0];
  // The picture comes from an earlier pass of the same submission. Metal 4 does not track that.
  [encoder barrierAfterQueueStages:MTLStageFragment beforeStages:MTLStageFragment visibilityOptions:MTL4VisibilityOptionDevice];
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

}
