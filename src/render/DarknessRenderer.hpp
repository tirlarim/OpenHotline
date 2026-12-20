#pragma once
#include "FramesInFlight.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#import <Metal/Metal.h>
#include <memory>
#include <span>

namespace oh {

struct ViewLight;
struct ViewBeam;
enum class Darkness : u8;

// Covers a dark room except around its lights.
class DarknessRenderer {
public:
  DarknessRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline, Darkness darkness);
  ~DarknessRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, std::span<const ViewLight> lights, std::span<const ViewBeam> beams, glm::vec2 view,
              FrameTime time);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
