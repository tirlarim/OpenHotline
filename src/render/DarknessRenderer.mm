#include "DarknessRenderer.hpp"
#include "ShaderTypes.h"
#include "errors/RuntimeError.hpp"
#include "scene/Story.hpp"
#include "scene/WalkRoom.hpp"
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <random>

namespace oh {

struct DarknessRenderer::Resources {
  struct Speck {
    glm::vec2 position;
    f32 direction;
    f32 turn;
    f32 size;
  };

  // Constants must start at a multiple of 256 bytes.
  static constexpr usize stride = (sizeof(DarknessUniforms) + 255) / 256 * 256;

  Darkness darkness;
  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  id<MTL4ArgumentTable> arguments;
  std::array<Speck, darknessSpecks> specks;
  // The flicker of one step.
  f32 base = 1;
  std::array<f32, darknessLights> flicker{};
  std::array<f32, darknessSpecks> twinkle{};
  std::optional<u64> step;
  std::mt19937 random{std::random_device{}()};
};

DarknessRenderer::DarknessRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline, Darkness darkness)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  state.darkness = darkness;
  state.queue = queue;
  state.pipeline = pipeline;
  state.uniforms = [device newBufferWithLength:maxFramesInFlight * Resources::stride options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxBufferBindCount = 1;
  state.arguments = [device newArgumentTableWithDescriptor:descriptor error:nil];
  if (!state.uniforms || !state.residency || !state.arguments) throw RuntimeError("Could not bind the lights of a dark room");
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [queue addResidencySet:state.residency];
  std::uniform_real_distribution<f32> amount(0, 1);
  for (auto& speck : state.specks) {
    speck = {{amount(state.random) * 480, amount(state.random) * 270}, amount(state.random) * 360, amount(state.random) * 8 - 4,
             1 + amount(state.random) * 3};
  }
}

DarknessRenderer::~DarknessRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void DarknessRenderer::encode(id<MTL4RenderCommandEncoder> encoder, std::span<const ViewLight> lights, std::span<const ViewBeam> beams,
                              glm::vec2 view, FrameTime time) {
  auto& state = *resources_;
  if (state.step != time.step) {
    std::uniform_real_distribution<f32> amount(0, 1);
    state.base = amount(state.random);
    for (auto& value : state.flicker) value = amount(state.random);
    for (auto& value : state.twinkle) value = amount(state.random);
    for (auto& speck : state.specks) {
      const auto radians = glm::radians(speck.direction);
      // The dust drifts in the view and comes back on the other side.
      const auto area = view + 32.0F;
      speck.position = glm::mod(speck.position + speck.size * glm::vec2(std::cos(radians), -std::sin(radians)) + area, area);
      speck.direction += speck.turn;
      if (amount(state.random) * 30 < 1) speck.turn = amount(state.random) * 8 - 4;
    }
    state.step = time.step;
  }
  DarknessUniforms uniforms{};
  // make_color_hsv(155, 5-random(5), 250+random(5))
  // objSequence12Light paints less white for the dream in the coma.
  const auto level = ((state.darkness == Darkness::Coma ? 200 : 250) + 5 * state.base) / 255;
  const auto saturation = (5 - 5 * state.base) / 255;
  const bool night = state.darkness != Darkness::Dusk;
  // objDiscoLights fills its surface with c_gray.
  constexpr f32 dusk = 128.0F / 255;
  uniforms.base = night ? simd_float4{level * (1 - saturation), level * (1 - saturation * 0.65F), level, 1} : simd_float4{dusk, dusk, dusk, 1};
  uniforms.view = {view.x, view.y};
  uniforms.lightCount = static_cast<u32>(std::min<usize>(lights.size(), darknessLights));
  for (usize index = 0; index < uniforms.lightCount; ++index) {
    const auto& light = lights[index];
    const auto flicker = state.flicker[index];
    const auto color = light.person || light.steady ? light.color : light.color * (0.9F + 0.1F * flicker);
    const auto radius = light.steady ? light.radius : light.person ? light.radius + 4 * flicker : light.radius * (1 + 0.1F * flicker);
    uniforms.lights[index] = {{color.r, color.g, color.b, 1}, {light.edge.r, light.edge.g, light.edge.b, 1}, {light.position.x, light.position.y}, radius};
  }
  uniforms.beamCount = static_cast<u32>(std::min<usize>(beams.size(), darknessBeams));
  for (usize index = 0; index < uniforms.beamCount; ++index) {
    const auto& beam = beams[index];
    auto& target = uniforms.beams[index];
    target.color = {beam.color.r, beam.color.g, beam.color.b, 1};
    target.end = {beam.end.r, beam.end.g, beam.end.b, 1};
    for (usize corner = 0; corner < beam.corners.size(); ++corner) target.corners[corner] = {beam.corners[corner].x, beam.corners[corner].y};
  }
  uniforms.speckCount = night ? darknessSpecks : 0;
  for (usize index = 0; index < uniforms.speckCount; ++index) {
    const auto& speck = state.specks[index];
    uniforms.specks[index] = {{1, 1, 1, 1}, {0, 0, 0, 1}, {speck.position.x - 16, speck.position.y - 16}, speck.size + 0.5F * state.twinkle[index]};
  }
  const auto offset = time.slot * Resources::stride;
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

}
