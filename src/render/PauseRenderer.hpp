#pragma once
#include <types/types.h>
#include <glm/vec2.hpp>
#import <Metal/Metal.h>
#include <memory>

namespace oh {

struct PausePicture;

// Keeps one finished frame and draws it behind the pause menu.
class PauseRenderer {
public:
  PauseRenderer(id<MTLDevice> device, id<MTLRenderPipelineState> pipeline);
  ~PauseRenderer();

  bool holds(glm::uvec2 size) const;
  // Returns a new render target for the frame. All earlier frames must be finished.
  id<MTLTexture> createPicture(glm::uvec2 size);
  // The pixel size is the size of a GMX pixel as a share of the picture.
  void encode(id<MTL4RenderCommandEncoder> encoder, const PausePicture& look, glm::vec2 pixelSize, usize slot);
  // Names the memory of this renderer to a frame. Call it once per frame, after everything is encoded.
  void use(id<MTL4CommandBuffer> commands) const;

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
