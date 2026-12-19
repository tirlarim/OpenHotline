#pragma once

#include <metal_stdlib>

struct FullscreenRaster {
  float4 position [[position]];
  float2 uv;
};

// One triangle that covers the viewport. The UV is (0, 0) in the top-left corner and (1, 1) in the bottom-right.
inline FullscreenRaster fullscreenTriangle(uint index) {
  constexpr float2 positions[] = {float2(-1, 1), float2(-1, -3), float2(3, 1)};
  constexpr float2 coords[] = {float2(0, 0), float2(0, 2), float2(2, 0)};
  return {float4(positions[index], 0, 1), coords[index]};
}
