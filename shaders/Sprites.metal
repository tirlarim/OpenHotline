#include <metal_stdlib>
#include "ShaderTypes.h"

using namespace metal;
using namespace oh;

struct SpriteRaster {
  float4 position [[position]];
  float2 texel;
  float4 tint;
  float coverage;
  uint layer [[flat]];
  float white;
  float surface;
  float smoothness;
};

vertex SpriteRaster staticSpriteVertex(const device SpriteVertex* vertices [[buffer(0)]], uint index [[vertex_id]]) {
  const SpriteVertex point = vertices[index];
  return {float4(point.position, 0, 1), point.texel, point.tint, point.coverage, point.layer, point.white, point.surface, point.smoothness};
}

// The texture is the atlas, or the pictures of the layers of a room.
fragment float4 staticSpriteFragment(SpriteRaster input [[stage_in]], texture2d_array<float> pixels [[texture(0)]]) {
  constexpr sampler nearestPixel(coord::pixel, filter::nearest, address::clamp_to_edge);
  constexpr sampler linearPixel(coord::pixel, filter::linear, address::clamp_to_edge);
  const float4 pixel = input.smoothness > 0 ? pixels.sample(linearPixel, input.texel, input.layer)
                                            : pixels.sample(nearestPixel, input.texel, input.layer);
  const float3 color = mix(pixel.rgb, float3(pixel.a), input.white);
  const float4 result(color * input.tint.rgb * input.tint.a, pixel.a * input.tint.a * input.coverage);
  // GMX blends the alpha of a surface like a color. A half transparent edge over a solid layer leaves a hole of
  // a * (1 - a), and the black outline below shows through it. That gives each layer of a text a dark edge.
  const float kept = 1 - input.surface * pixel.a * (1 - pixel.a);
  return float4(result.rgb * kept, 1 - (1 - result.a) * kept);
}

// Floor shadows and gradients have no texture, but smoke has one.
fragment float4 staticShadowFragment(SpriteRaster input [[stage_in]], texture2d_array<float> pixels [[texture(0)]]) {
  constexpr sampler nearestPixel(coord::pixel, filter::nearest, address::clamp_to_edge);
  const float3 picture = pixels.sample(nearestPixel, input.texel, input.layer).rgb;
  return float4(mix(float3(1), picture, input.surface) * input.tint.rgb, input.tint.a);
}
