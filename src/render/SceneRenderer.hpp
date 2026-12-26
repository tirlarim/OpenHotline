#pragma once
#include "FramesInFlight.hpp"
#import <Metal/Metal.h>
#include <memory>

namespace oh {

class TextureAtlas;
class TrailRenderer;
struct GmxScene;

// Draws a whole scene that is new in every frame, such as the results.
// A transparent clear color keeps the picture behind the scene.
class SceneRenderer {
public:
  SceneRenderer(const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows);
  ~SceneRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, const GmxScene& scene, FrameTime time, TrailRenderer* trail = nullptr);
  // Names the memory of this renderer to a frame. Call it once per frame, after everything is encoded.
  void use(id<MTL4CommandBuffer> commands) const;

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
