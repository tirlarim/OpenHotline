#include "Fullscreen.h"

using namespace metal;

// Copies a finished frame to the drawable.
vertex FullscreenRaster presentVertex(uint index [[vertex_id]]) {
  return fullscreenTriangle(index);
}

fragment float4 presentFragment(FullscreenRaster input [[stage_in]], texture2d<float> frame [[texture(0)]]) {
  constexpr sampler nearestPixel(filter::nearest, address::clamp_to_edge);
  return frame.sample(nearestPixel, input.uv);
}
