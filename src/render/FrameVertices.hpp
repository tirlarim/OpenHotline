#pragma once
#include "FramesInFlight.hpp"
#include "ShaderTypes.h"
#include <types/types.h>
#import <Metal/Metal.h>
#include <array>
#include <vector>

namespace oh {

// One vertex buffer per frame slot, so a frame never overwrites vertices that the GPU still reads.
class FrameVertices {
public:
  FrameVertices() = default;
  FrameVertices(id<MTLDevice> device, id<MTLResidencySet> residency) : device_(device), residency_(residency) {}

  // Copies the vertices into the buffer of a finished slot and returns their address.
  // A larger frame replaces only that buffer. The other slots can still be in flight.
  MTLGPUAddress upload(const std::vector<SpriteVertex>& vertices, usize slot);

private:
  id<MTLDevice> device_;
  id<MTLResidencySet> residency_;
  std::array<id<MTLBuffer>, maxFramesInFlight> buffers_;
};

}
