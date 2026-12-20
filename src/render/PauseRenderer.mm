#include "PauseRenderer.hpp"
#include "FramesInFlight.hpp"
#include "Pipeline.hpp"
#include "ShaderTypes.h"
#include "errors/RuntimeError.hpp"
#include "scene/PauseMenu.hpp"
#include <cstring>

namespace oh {

struct PauseRenderer::Resources {
  // Metal 4 reads constants through addresses, which need this alignment at most.
  static constexpr usize stride = 256;
  static_assert(sizeof(PauseUniforms) <= stride);

  id<MTLDevice> device;
  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  id<MTLTexture> picture;
  id<MTL4ArgumentTable> arguments;
};

PauseRenderer::PauseRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline)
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
  if (!state.uniforms || !state.residency || !state.arguments) throw RuntimeError("Could not bind the pause picture");
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [queue addResidencySet:state.residency];
}

PauseRenderer::~PauseRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

bool PauseRenderer::holds(glm::uvec2 size) const {
  const auto picture = resources_->picture;
  return picture && picture.width == size.x && picture.height == size.y;
}

id<MTLTexture> PauseRenderer::createPicture(glm::uvec2 size) {
  auto& state = *resources_;
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat
      width:size.x height:size.y mipmapped:NO];
  descriptor.storageMode = MTLStorageModePrivate;
  descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
  id<MTLTexture> picture = [state.device newTextureWithDescriptor:descriptor];
  if (!picture) throw RuntimeError("Could not allocate the pause picture");
  picture.label = @"Paused game";
  if (state.picture) [state.residency removeAllocation:state.picture];
  [state.residency addAllocation:picture];
  [state.residency commit];
  [state.arguments setTexture:picture.gpuResourceID atIndex:0];
  state.picture = picture;
  return picture;
}

void PauseRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const PausePicture& look, glm::vec2 pixelSize, usize slot) {
  auto& state = *resources_;
  const auto offset = slot * Resources::stride;
  const auto shift = look.offset * pixelSize;
  const PauseUniforms uniforms{{look.tint.r, look.tint.g, look.tint.b, 1}, {shift.x, shift.y}, {look.firstAlpha, look.secondAlpha}};
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  // The picture can come from an earlier pass of the same submission. Metal 4 does not track that.
  [encoder barrierAfterQueueStages:MTLStageFragment beforeStages:MTLStageFragment visibilityOptions:MTL4VisibilityOptionDevice];
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

}
