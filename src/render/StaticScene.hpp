#pragma once
#include "scene/GmxScene.hpp"
#include <types/types.h>
#import <Metal/Metal.h>
#include <filesystem>
#include <span>

namespace oh {

class TextureAtlas;

id<MTLTexture> makeSceneTexture(id<MTLDevice> device, PixelRect camera, MTLTextureType type, usize layers);
// Draws each scene into its layer of the target, all in one submission.
void renderScenes(std::span<const GmxScene> scenes, id<MTLTexture> target, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                  id<MTLRenderPipelineState> shadows);
// The whole picture of one scene, for a file or a test.
id<MTLTexture> renderStaticScene(const GmxScene& scene, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                                 id<MTLRenderPipelineState> shadows);
void writeScenePNG(id<MTLTexture> texture, const std::filesystem::path& output);

}
