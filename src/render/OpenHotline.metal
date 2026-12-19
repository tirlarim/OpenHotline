#include <metal_stdlib>

using namespace metal;

struct Vertex {
  float2 position;
  float2 uv;
  float4 tint;
};

struct SpriteVertex {
  float4 position [[position]];
  float2 uv;
  float4 tint;
};

vertex SpriteVertex staticSpriteVertex(const device Vertex* vertices [[buffer(0)]], uint index [[vertex_id]]) {
  const Vertex point = vertices[index];
  return {float4(point.position, 0, 1), point.uv, point.tint};
}

fragment float4 staticSpriteFragment(SpriteVertex input [[stage_in]], texture2d<float> pixels [[texture(0)]]) {
  constexpr sampler nearestPixel(filter::nearest, address::clamp_to_edge);
  const float4 pixel = pixels.sample(nearestPixel, input.uv);
  return float4(pixel.rgb * input.tint.rgb * input.tint.a, pixel.a * input.tint.a);
}

fragment float4 staticShadowFragment(SpriteVertex input [[stage_in]]) {
  return input.tint;
}

struct PresentVertex {
  float4 position [[position]];
  float2 uv;
};

vertex PresentVertex presentVertex(uint index [[vertex_id]]) {
  constexpr float2 positions[] = {float2(-1, 1), float2(-1, -3), float2(3, 1)};
  constexpr float2 coords[] = {float2(0, 0), float2(0, 2), float2(2, 0)};
  return {float4(positions[index], 0, 1), coords[index]};
}

fragment float4 presentFragment(PresentVertex input [[stage_in]], texture2d<float> frame [[texture(0)]]) {
  constexpr sampler nearestPixel(filter::nearest, address::clamp_to_edge);
  return frame.sample(nearestPixel, input.uv);
}

struct ScanlineUniforms {
  float2 guiSize;
  float2 offset;
};

fragment float4 scanlineFragment(PresentVertex input [[stage_in]],
                                 texture2d<float> tile [[texture(0)]],
                                 constant ScanlineUniforms& uniforms [[buffer(0)]]) {
  constexpr sampler nearestTile(filter::nearest, address::repeat);
  const float2 tileSize = float2(tile.get_width(), tile.get_height());
  return tile.sample(nearestTile, (input.uv * uniforms.guiSize - uniforms.offset) / tileSize);
}
