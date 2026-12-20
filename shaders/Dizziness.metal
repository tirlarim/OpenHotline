#include "Fullscreen.h"
#include "ShaderTypes.h"

using namespace metal;
using namespace openhotline;

// objDizzy: the patient sees the room twice more, each time in another color and beside its place, and the edge of the
// picture glows. Everything grows with his dizziness.
vertex FullscreenRaster dizzinessVertex(uint index [[vertex_id]]) {
  return fullscreenTriangle(index);
}

fragment float4 dizzinessFragment(FullscreenRaster input [[stage_in]],
                                  texture2d<float> room [[texture(0)]],
                                  constant DizzinessUniforms& uniforms [[buffer(0)]]) {
  constexpr sampler linearPixel(filter::linear, address::clamp_to_edge);
  const float3 picture = room.sample(linearPixel, input.uv).rgb;
  float3 ghosts = 0;
  for (uint index = 0; index < dizzinessGhosts; ++index) {
    ghosts += room.sample(linearPixel, input.uv - uniforms.offsets[index]).rgb * uniforms.colors[index].rgb;
  }
  // GMX adds a circle that is black in the middle. It stretches with the view.
  const float glow = min(1.0, length(input.uv - 0.5) / uniforms.glowRadius) * uniforms.glow;
  return float4(mix(picture, ghosts, uniforms.strength) + glow, 1);
}
