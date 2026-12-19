#include "Fullscreen.h"
#include "ShaderTypes.h"

using namespace metal;
using namespace openhotline;

// objLightingEngine and objTutorialLight. They paint white on a surface, take the lights out of it, add
// specks of dust, and subtract the result from the picture. Only the lit places stay visible.
// objDiscoLights does the same with gray, with beams and without dust.
vertex FullscreenRaster darknessVertex(uint index [[vertex_id]]) {
  return fullscreenTriangle(index);
}

fragment float4 darknessFragment(FullscreenRaster input [[stage_in]], constant DarknessUniforms& uniforms [[buffer(0)]]) {
  const float2 position = input.uv * uniforms.view;
  const auto brightness = [&](DarknessSpot spot) {
    const float way = distance(position, spot.center) / spot.radius;
    return way < 1 ? mix(spot.color.rgb, spot.edge.rgb, way) : float3(0);
  };
  float3 darkness = uniforms.base.rgb;
  for (uint index = 0; index < uniforms.lightCount; ++index) {
    darkness *= 1 - brightness(uniforms.lights[index]);
  }
  for (uint index = 0; index < uniforms.beamCount; ++index) {
    const DarknessBeam beam = uniforms.beams[index];
    const float2 left = beam.corners[1] - beam.corners[0];
    const float2 right = beam.corners[2] - beam.corners[0];
    const float2 way = position - beam.corners[0];
    const float area = left.x * right.y - left.y * right.x;
    const float2 share = float2(way.x * right.y - way.y * right.x, left.x * way.y - left.y * way.x) / area;
    const float passed = share.x + share.y;
    if (share.x >= 0 && share.y >= 0 && passed <= 1) darkness *= 1 - mix(beam.color.rgb, beam.end.rgb, passed);
  }
  for (uint index = 0; index < uniforms.speckCount; ++index) {
    darkness = saturate(darkness + brightness(uniforms.specks[index]));
  }
  return float4(darkness, 0);
}
