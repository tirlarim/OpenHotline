#pragma once

// Data that C++ writes and the shaders read. Both sides include this file, so the layouts cannot drift apart.
// <simd/simd.h> gives the same vector types, sizes and alignments to C++ and to Metal.
#include <simd/simd.h>

// Metal needs an address space for constants at file scope.
#ifdef __METAL_VERSION__
#define OPENHOTLINE_CONSTANT constant constexpr
#else
#define OPENHOTLINE_CONSTANT inline constexpr
#endif

namespace oh {

struct SpriteVertex {
  // Normalized device coordinates.
  simd_float2 position;
  // In pixels of the layer.
  simd_float2 texel;
  // Straight alpha. The sprite shader multiplies it into the premultiplied texture.
  simd_float4 tint;
  // How much the sprite hides what is behind it: 1 for a normal sprite and 0 for one that only adds light.
  float coverage;
  // The layer of the array texture.
  unsigned int layer;
  // 1 paints the shape of the sprite white before the tint.
  float white;
  // 1 draws the sprite as one layer of a GMX surface. A shadow has the picture of its texture with 1, and one color with 0.
  float surface;
  // 1 blends neighboring pixels, and 0 keeps them sharp.
  float smoothness;
};

struct ScanlineUniforms {
  simd_float2 guiSize;
  // In GUI pixels.
  simd_float2 offset;
};

struct DarknessSpot {
  // In the middle and at the edge.
  simd_float4 color;
  simd_float4 edge;
  // In GMX pixels from the top-left corner of the view.
  simd_float2 center;
  float radius;
};

// A triangle that changes its color from the first corner to the far side.
struct DarknessBeam {
  simd_float4 color;
  simd_float4 end;
  simd_float2 corners[3];
};

OPENHOTLINE_CONSTANT unsigned int darknessLights = 16;
OPENHOTLINE_CONSTANT unsigned int darknessBeams = 16;
OPENHOTLINE_CONSTANT unsigned int darknessSpecks = 29;

struct DarknessUniforms {
  simd_float4 base;
  simd_float2 view;
  unsigned int lightCount;
  unsigned int beamCount;
  unsigned int speckCount;
  DarknessSpot lights[darknessLights];
  DarknessBeam beams[darknessBeams];
  DarknessSpot specks[darknessSpecks];
};

OPENHOTLINE_CONSTANT unsigned int dizzinessGhosts = 2;

struct DizzinessUniforms {
  simd_float4 colors[dizzinessGhosts];
  // In UV units.
  simd_float2 offsets[dizzinessGhosts];
  // The share of the two ghosts in the picture.
  float strength;
  // The light at the edge, and the distance from the middle where it is full.
  float glow;
  float glowRadius;
};

// One picture that is drawn into another one.
struct TrailUniforms {
  simd_float4 tint;
  // The size of the target in pixels of any kind.
  simd_float2 view;
  float scale;
  // In radians.
  float angle;
};

struct PauseUniforms {
  simd_float4 tint;
  // The shift of the two copies, in UV units.
  simd_float2 offset;
  // The opacity of the first and the second copy.
  simd_float2 alpha;
};

}
