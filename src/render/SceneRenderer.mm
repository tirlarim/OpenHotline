#include "SceneRenderer.hpp"
#include "FrameVertices.hpp"
#include "SpriteQuads.hpp"
#include "TextureAtlas.hpp"
#include "TrailRenderer.hpp"
#include "VignetteFlicker.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/GmxScene.hpp"
#include <vector>

namespace oh {

struct SceneRenderer::Resources {
  const TextureAtlas& atlas;
  id<MTLRenderPipelineState> sprites;
  id<MTLRenderPipelineState> shadows;
  id<MTLResidencySet> residency;
  FrameVertices vertices;
  std::vector<SpriteVertex> frame;
  VignetteFlicker vignette;
};

SceneRenderer::SceneRenderer(const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows)
    : resources_(new Resources{.atlas = atlas, .sprites = sprites, .shadows = shadows}) {
  auto& state = *resources_;
  state.residency = [atlas.device() newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  if (!state.residency) throw RuntimeError("Could not allocate the scene renderer resources");
  state.vertices = FrameVertices(atlas.device(), state.residency);
}

SceneRenderer::~SceneRenderer() = default;

void SceneRenderer::use(id<MTL4CommandBuffer> commands) const {
  [commands useResidencySet:resources_->residency];
}

void SceneRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const GmxScene& scene, FrameTime time, TrailRenderer* trail) {
  auto& state = *resources_;
  const auto spriteVertices = (scene.draws.size() + 1) * 6;
  const auto vignetteVertices = scene.vignette ? VignetteFlicker::vertexCount : 0;
  state.frame.clear();
  state.frame.reserve(spriteVertices + vignetteVertices);
  const auto add = [&](const SpriteDraw& draw) {
    appendSprite(state.frame, draw, origin(scene.camera), size(scene.camera), state.atlas);
  };
  const SpriteDraw backdrop{{}, {0, 0, 1, 1}, {}, {},
                            {static_cast<f32>(scene.camera.width), static_cast<f32>(scene.camera.height)},
                            0, scene.clearColor};
  add(backdrop);
  for (const auto& draw : scene.draws) add(draw);
  if (scene.vignette) state.vignette.append(state.frame, *scene.vignette, time.step);
  const auto address = state.vertices.upload(state.frame, time.slot);

  [state.atlas.arguments() setAddress:address atIndex:0];
  [encoder setArgumentTable:state.atlas.arguments() atStages:MTLRenderStageVertex | MTLRenderStageFragment];
  // The backdrop comes first, so each sprite is one place behind its index.
  const auto subtracts = [&](usize quad) { return quad > 0 && scene.draws[quad - 1].subtract; };
  const auto quads = scene.draws.size() + 1;
  const auto trailPlace = trail && scene.trail ? scene.trail->place + 1 : quads;
  for (usize index = 0; index < quads;) {
    if (index == trailPlace) {
      trail->encode(encoder, *scene.trail, size(scene.camera), time.slot);
      [encoder setArgumentTable:state.atlas.arguments() atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    }
    auto end = index + 1;
    while (end < quads && end != trailPlace && subtracts(end) == subtracts(index)) ++end;
    [encoder setRenderPipelineState:subtracts(index) ? state.shadows : state.sprites];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:(end - index) * 6];
    index = end;
  }
  if (scene.vignette) {
    [encoder setRenderPipelineState:state.shadows];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:spriteVertices vertexCount:vignetteVertices];
  }
}

}
