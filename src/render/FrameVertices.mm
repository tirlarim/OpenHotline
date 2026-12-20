#include "FrameVertices.hpp"
#include "errors/RuntimeError.hpp"
#include <algorithm>
#include <cstring>

namespace oh {

MTLGPUAddress FrameVertices::upload(const std::vector<SpriteVertex>& vertices, usize slot) {
  auto& buffer = buffers_.at(slot);
  const auto bytes = vertices.size() * sizeof(SpriteVertex);
  if (bytes > buffer.length) {
    id<MTLBuffer> larger = [device_ newBufferWithLength:std::max(bytes, buffer.length * 2)
                                                options:MTLResourceStorageModeShared];
    if (!larger) throw RuntimeError("Could not allocate {} bytes of frame vertices", bytes);
    if (buffer) [residency_ removeAllocation:buffer];
    [residency_ addAllocation:larger];
    [residency_ commit];
    buffer = larger;
  }
  std::memcpy(buffer.contents, vertices.data(), bytes);
  return buffer.gpuAddress;
}

}
