#pragma once
#include <types/types.h>
#include <glm/vec2.hpp>
#import <Metal/Metal.h>
#include <memory>

namespace oh {

class TextureAtlas;
struct PictureTrail;

// Keeps the picture of a PictureTrail from step to step.
class TrailRenderer {
public:
  TrailRenderer(const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> straight, id<MTLRenderPipelineState> additive);
  ~TrailRenderer();

  // Goes on to the step of the trail, in passes of its own. Call this before the pass that draws the scene.
  void advance(id<MTL4CommandBuffer> commands, const PictureTrail& trail, usize slot);
  // Adds the picture to the scene.
  void encode(id<MTL4RenderCommandEncoder> encoder, const PictureTrail& trail, glm::vec2 viewSize, usize slot);
  // Names the memory of this renderer to a frame. Call it once per frame, after everything is encoded.
  void use(id<MTL4CommandBuffer> commands) const;

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
