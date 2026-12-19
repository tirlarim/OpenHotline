#include "Fullscreen.h"
#include "ShaderTypes.h"

using namespace metal;
using namespace openhotline;

// objLightingEngine and objTutorialLight. They paint white on a surface, take the lights out of it, add
// specks of dust, and subtract the result from the picture. Only the lit places stay visible.
vertex FullscreenRaster darknessVertex(uint index [[vertex_id]]) {
  return fullscreenTriangle(index);
}

fragment float4 darknessFragment(FullscreenRaster input [[stage_in]], constant DarknessUniforms& uniforms [[buffer(0)]]) {
  const float2 position = input.uv * uniforms.view;
  const auto falloff = [&](DarknessSpot spot) { return saturate(1 - distance(position, spot.center) / spot.radius); };
  float3 darkness = uniforms.base.rgb;
  for (uint index = 0; index < uniforms.lightCount; ++index) {
    darkness *= 1 - uniforms.lights[index].color.rgb * falloff(uniforms.lights[index]);
  }
  for (uint index = 0; index < darknessSpecks; ++index) {
    darkness = saturate(darkness + falloff(uniforms.specks[index]));
  }
  return float4(darkness, 0);
}
