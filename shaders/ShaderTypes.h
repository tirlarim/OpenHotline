#pragma once

// Data that C++ writes and the shaders read. Both sides include this file, so the layouts cannot drift apart.
// <simd/simd.h> gives the same vector types, sizes and alignments to C++ and to Metal.
#include <simd/simd.h>

namespace openhotline {

struct SpriteVertex {
  // Normalized device coordinates.
  simd_float2 position;
  simd_float2 uv;
  // Straight alpha. The sprite shader multiplies it into the premultiplied texture.
  simd_float4 tint;
  // How much the sprite hides what is behind it: 1 for a normal sprite and 0 for one that only adds light.
  float coverage;
};

struct ScanlineUniforms {
  simd_float2 guiSize;
  // In GUI pixels.
  simd_float2 offset;
};

struct PauseUniforms {
  simd_float4 tint;
  // The shift of the two copies, in UV units.
  simd_float2 offset;
  // The opacity of the first and the second copy.
  simd_float2 alpha;
};

}
