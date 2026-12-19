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
};

struct ScanlineUniforms {
  simd_float2 guiSize;
  // In GUI pixels.
  simd_float2 offset;
};

}
