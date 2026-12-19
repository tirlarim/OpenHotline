#include "Fullscreen.h"
#include "ShaderTypes.h"

using namespace metal;
using namespace openhotline;

// Draws the frozen game twice, with a small shift in opposite directions, on black.
vertex FullscreenRaster pauseVertex(uint index [[vertex_id]]) {
  return fullscreenTriangle(index);
}

fragment float4 pauseFragment(FullscreenRaster input [[stage_in]],
                              texture2d<float> picture [[texture(0)]],
                              constant PauseUniforms& uniforms [[buffer(0)]]) {
  constexpr sampler linearPixel(filter::linear, address::clamp_to_edge);
  const float3 first = picture.sample(linearPixel, input.uv - uniforms.offset).rgb;
  const float3 second = picture.sample(linearPixel, input.uv + uniforms.offset).rgb;
  return float4(mix(first * uniforms.alpha.x, second, uniforms.alpha.y) * uniforms.tint.rgb, 1);
}
