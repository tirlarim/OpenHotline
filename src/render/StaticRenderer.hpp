#pragma once

#include "scene/GmxScene.hpp"

#import <Metal/Metal.h>

namespace openhotline {

inline constexpr auto scenePixelFormat = MTLPixelFormatBGRA8Unorm;

enum class BlendMode { Replace, PremultipliedAlpha, Subtract };

id<MTLRenderPipelineState> makePipeline(id<MTL4Compiler> compiler, id<MTLLibrary> library,
                                        NSString* vertex, NSString* fragment, BlendMode blend);
id<MTLTexture> renderStaticScene(const GmxScene& scene, id<MTLDevice> device,
                                  id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> spritePipeline,
                                  id<MTLRenderPipelineState> shadowPipeline);
void writeScenePNG(id<MTLTexture> texture, const std::filesystem::path& output);

}
