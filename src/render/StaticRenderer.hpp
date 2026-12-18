#pragma once

#include "scene/GmxScene.hpp"

#import <Metal/Metal.h>

namespace openhotline {

inline constexpr auto scenePixelFormat = MTLPixelFormatBGRA8Unorm;

id<MTLRenderPipelineState> makePipeline(id<MTL4Compiler> compiler, id<MTLLibrary> library,
                                        NSString* vertex, NSString* fragment, bool blend);
id<MTLTexture> renderStaticScene(const GmxScene& scene, id<MTLDevice> device,
                                  id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline);
void writeScenePNG(id<MTLTexture> texture, const std::filesystem::path& output);

}
