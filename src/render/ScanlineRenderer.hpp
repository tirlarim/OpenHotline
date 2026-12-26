#pragma once
#include "FramesInFlight.hpp"
#include <glm/vec2.hpp>
#import <Metal/Metal.h>
#include <memory>

namespace oh {

class TextureAtlas;
struct ScanlineArt;

// The lines of an old screen over the whole picture. They jump to another place in every step.
class ScanlineRenderer {
public:
  ScanlineRenderer(const ScanlineArt& art, const TextureAtlas& atlas, id<MTLRenderPipelineState> pipeline);
  ~ScanlineRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, glm::vec2 viewScale, FrameTime time);
  // Names the memory of this renderer to a frame. Call it once per frame, after everything is encoded.
  void use(id<MTL4CommandBuffer> commands) const;

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
