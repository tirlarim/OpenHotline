#include <metal_stdlib>

#include "ShaderTypes.h"

using namespace metal;
using namespace openhotline;

struct TrailRaster {
  float4 position [[position]];
  float2 uv;
};

// Two triangles with the whole picture, turned and enlarged around the middle of the target.
vertex TrailRaster trailVertex(constant TrailUniforms& trail [[buffer(0)]], uint index [[vertex_id]]) {
  const float2 uv(index == 1 || index == 4 || index == 5 ? 1 : 0, index == 2 || index == 3 || index == 5 ? 1 : 0);
  const float2 place = (uv - 0.5) * trail.view * trail.scale;
  const float c = cos(trail.angle);
  const float s = sin(trail.angle);
  const float2 turned(c * place.x + s * place.y, c * place.y - s * place.x);
  return {float4(turned.x * 2 / trail.view.x, -turned.y * 2 / trail.view.y, 0, 1), uv};
}

// The alpha stays straight, as in the surfaces of GMX.
fragment float4 trailFragment(TrailRaster input [[stage_in]], constant TrailUniforms& trail [[buffer(0)]], texture2d_array<float> picture [[texture(0)]]) {
  constexpr sampler smooth(filter::linear, address::clamp_to_edge);
  return picture.sample(smooth, input.uv, 0) * trail.tint;
}
