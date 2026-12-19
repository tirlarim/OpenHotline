#include "Fullscreen.h"
#include "ShaderTypes.h"

using namespace metal;
using namespace openhotline;

// Repeats the GMX scanline tile over the whole view.
vertex FullscreenRaster scanlineVertex(uint index [[vertex_id]]) {
  return fullscreenTriangle(index);
}

fragment float4 scanlineFragment(FullscreenRaster input [[stage_in]],
                                 texture2d<float> tile [[texture(0)]],
                                 constant ScanlineUniforms& uniforms [[buffer(0)]]) {
  constexpr sampler nearestTile(filter::nearest, address::repeat);
  const float2 tileSize = float2(tile.get_width(), tile.get_height());
  return tile.sample(nearestTile, (input.uv * uniforms.guiSize - uniforms.offset) / tileSize);
}
