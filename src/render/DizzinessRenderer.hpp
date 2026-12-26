#pragma once
#include <types/types.h>
#include <glm/vec2.hpp>
#import <Metal/Metal.h>
#include <memory>

namespace oh {

struct DizzyView;

// Draws the picture of the room as a dizzy player sees it.
class DizzinessRenderer {
public:
  DizzinessRenderer(id<MTLDevice> device, id<MTLRenderPipelineState> pipeline);
  ~DizzinessRenderer();

  // A render target for the room in this frame. Its slot must be finished.
  id<MTLTexture> picture(glm::uvec2 size, usize slot);
  void encode(id<MTL4RenderCommandEncoder> encoder, const DizzyView& look, glm::vec2 view, usize slot);
  // Names the memory of this renderer to a frame. Call it once per frame, after everything is encoded.
  void use(id<MTL4CommandBuffer> commands) const;

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
