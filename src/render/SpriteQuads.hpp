#pragma once
#include "ShaderTypes.h"
#include "gmx/AtlasIndex.hpp"
#include "scene/GmxScene.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <simd/simd.h>
#include <vector>

namespace oh {

class TextureAtlas;
struct FollowCamera;

// The color of a draw, from 0 to 1 in each channel.
simd_float4 rgba(u32 packed);

glm::vec2 origin(PixelRect rectangle);
glm::vec2 size(PixelRect rectangle);

// Appends two triangles with the visible part of an image.
void appendQuad(std::vector<SpriteVertex>& vertices, const SpriteDraw& draw, glm::vec2 viewOrigin, glm::vec2 viewSize,
                const gmx::AtlasImage& image, const FollowCamera* follow = nullptr);

// Appends a sprite with its image from the atlas.
void appendSprite(std::vector<SpriteVertex>& vertices, const SpriteDraw& draw, glm::vec2 viewOrigin, glm::vec2 viewSize,
                  const TextureAtlas& atlas, const FollowCamera* follow = nullptr);

}
