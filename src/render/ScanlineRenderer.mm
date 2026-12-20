#include "ScanlineRenderer.hpp"
#include "ShaderTypes.h"
#include "TextureAtlas.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/PauseMenu.hpp"
#include <cstring>
#include <optional>
#include <random>

namespace oh {

struct ScanlineRenderer::Resources {
  // Metal 4 reads constants through addresses, which need this alignment at most.
  static constexpr usize stride = 256;
  static_assert(sizeof(ScanlineUniforms) <= stride);

  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  id<MTLTexture> tile;
  id<MTL4ArgumentTable> arguments;
  simd_float2 guiSize;
  simd_float2 offset{};
  std::optional<u64> step;
  std::mt19937 random{std::random_device{}()};
};

ScanlineRenderer::ScanlineRenderer(const ScanlineArt& art, const TextureAtlas& atlas, id<MTLRenderPipelineState> pipeline)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  id<MTLDevice> device = atlas.device();
  state.queue = atlas.queue();
  state.pipeline = pipeline;
  state.tile = atlas.copy(art.tile.texture);
  state.guiSize = {static_cast<f32>(art.gui.width), static_cast<f32>(art.gui.height)};
  state.uniforms = [device newBufferWithLength:maxFramesInFlight * Resources::stride options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxTextureBindCount = 1;
  descriptor.maxBufferBindCount = 1;
  state.arguments = [device newArgumentTableWithDescriptor:descriptor error:nil];
  if (!state.uniforms || !state.residency || !state.arguments) {
    throw RuntimeError("Could not bind the GMX scanline overlay");
  }
  [state.arguments setTexture:state.tile.gpuResourceID atIndex:0];
  [state.residency addAllocation:state.tile];
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [state.queue addResidencySet:state.residency];
}

ScanlineRenderer::~ScanlineRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void ScanlineRenderer::encode(id<MTL4RenderCommandEncoder> encoder, glm::vec2 viewScale, FrameTime time) {
  auto& state = *resources_;
  const auto offset = time.slot * Resources::stride;
  // objScanlines samples random(32) independently on each axis in every Draw GUI event.
  // GMX draws once per step.
  if (state.step != time.step) {
    std::uniform_real_distribution<f32> phase(0, 32);
    state.offset = {phase(state.random), phase(state.random)};
    state.step = time.step;
  }
  const ScanlineUniforms uniforms{state.guiSize * simd_float2{viewScale.x, viewScale.y}, state.offset};
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

}
