#include <metal_stdlib>

#include "ShaderTypes.h"

using namespace metal;
using namespace openhotline;

struct SpriteRaster {
  float4 position [[position]];
  float2 uv;
  float4 tint;
  float coverage;
  float white;
};

vertex SpriteRaster staticSpriteVertex(const device SpriteVertex* vertices [[buffer(0)]], uint index [[vertex_id]]) {
  const SpriteVertex point = vertices[index];
  return {float4(point.position, 0, 1), point.uv, point.tint, point.coverage, point.white};
}

fragment float4 staticSpriteFragment(SpriteRaster input [[stage_in]], texture2d<float> pixels [[texture(0)]]) {
  constexpr sampler nearestPixel(filter::nearest, address::clamp_to_edge);
  const float4 pixel = pixels.sample(nearestPixel, input.uv);
  const float3 color = mix(pixel.rgb, float3(pixel.a), input.white);
  return float4(color * input.tint.rgb * input.tint.a, pixel.a * input.tint.a * input.coverage);
}

// Floor shadows and gradients have no texture.
fragment float4 staticShadowFragment(SpriteRaster input [[stage_in]]) {
  return input.tint;
}
