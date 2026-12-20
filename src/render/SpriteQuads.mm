#include "SpriteQuads.hpp"
#include "TextureAtlas.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/PlayerView.hpp"
#include <glm/common.hpp>
#include <glm/mat2x2.hpp>
#include <glm/trigonometric.hpp>
#include <array>
#include <cmath>
#include <span>

namespace oh {

namespace {

f32 unit(u32 value, u32 shift) {
  return static_cast<f32>((value >> shift) & 255U) / 255.0F;
}

// The color between the corners of the whole sprite, because the visible part has its corners further inside.
simd_float4 blendCorners(const std::array<u32, 4>& colors, glm::vec2 share) {
  const auto across = [&](usize left) { return rgba(colors[left]) * (1 - share.x) + rgba(colors[left + 1]) * share.x; };
  return across(0) * (1 - share.y) + across(2) * share.y;
}

}

simd_float4 rgba(u32 packed) {
  return {unit(packed, 0), unit(packed, 8), unit(packed, 16), unit(packed, 24)};
}

glm::vec2 origin(PixelRect rectangle) { return {rectangle.x, rectangle.y}; }
glm::vec2 size(PixelRect rectangle) { return {rectangle.width, rectangle.height}; }

// Appends two triangles with the visible part of an image.
void appendQuad(std::vector<SpriteVertex>& vertices, const SpriteDraw& draw, glm::vec2 viewOrigin, glm::vec2 viewSize,
                const gmx::AtlasImage& image, const FollowCamera* follow) {
  auto source = draw.source;
  if (!source.width && !source.height) source = {0, 0, image.size.x, image.size.y};
  if (source.width <= 0 || source.height <= 0 || source.x < 0 || source.y < 0 ||
      source.x > image.size.x - source.width || source.y > image.size.y - source.height) {
    throw RuntimeError("GMX source rectangle exceeds its texture: {}", draw.texture.string());
  }
  const glm::ivec2 sourceStart(source.x, source.y);
  const glm::ivec2 sourceSize(source.width, source.height);
  const auto& place = image.place;
  const auto start = glm::max(sourceStart, image.offset);
  const auto end = glm::min(sourceStart + sourceSize, image.offset + glm::ivec2(place.width, place.height));
  if (start.x >= end.x || start.y >= end.y) {
    // Every sprite has six vertices, so the renderers can count them.
    vertices.resize(vertices.size() + 6);
    return;
  }
  const auto inSource = glm::vec2(start - sourceStart);
  const auto inLayer = glm::vec2(glm::ivec2(place.x, place.y) + start - image.offset);
  const auto visible = glm::vec2(end - start);

  const auto radians = glm::radians(draw.rotation);
  const auto cosine = std::cos(radians);
  const auto sine = std::sin(radians);
  const glm::mat2 rotation(cosine, -sine, sine, cosine);
  const auto viewRotation = follow ? follow->rotation() : glm::mat2(1);
  const auto tint = rgba(draw.color);
  constexpr std::array corners{glm::vec2{0, 0}, glm::vec2{1, 0}, glm::vec2{0, 1},
                               glm::vec2{0, 1}, glm::vec2{1, 0}, glm::vec2{1, 1}};
  for (const auto corner : corners) {
    const auto pixel = inSource + corner * visible;
    // The share of the whole source, from (0, 0) to (1, 1).
    const auto share = pixel / glm::vec2(sourceSize);
    const glm::vec2 lean{(1 - share.x) * share.y * draw.slant, 0};
    const auto world = draw.position + rotation * ((pixel - draw.origin) * draw.scale + lean);
    const auto view = follow ? viewRotation * (world - follow->center) + viewSize * 0.5F
                             : world - viewOrigin;
    const auto blend = draw.gradient ? draw.gradient->horizontal ? share.x : share.y : 0.0F;
    const auto color = draw.corners ? blendCorners(*draw.corners, share) : blend == 0 ? tint : blend == 1 ? rgba(draw.gradient->endColor)
                                                      : tint + (rgba(draw.gradient->endColor) - tint) * blend;
    const auto texel = inLayer + corner * visible;
    vertices.push_back({
        {view.x * 2 / viewSize.x - 1, 1 - view.y * 2 / viewSize.y},
        {texel.x, texel.y},
        color,
        draw.additive ? 0.0F : 1.0F,
        image.layer,
        draw.white ? 1.0F : 0.0F,
        draw.surface || (draw.subtract && !draw.texture.empty()) ? 1.0F : 0.0F,
        draw.smooth ? 1.0F : 0.0F
    });
  }
}

// Appends a sprite with its image from the atlas.
void appendSprite(std::vector<SpriteVertex>& vertices, const SpriteDraw& draw, glm::vec2 viewOrigin, glm::vec2 viewSize,
                  const TextureAtlas& atlas, const FollowCamera* follow) {
  const auto& image = atlas.image(draw.texture);
  if (!draw.texture.empty()) {
    appendQuad(vertices, draw, viewOrigin, viewSize, image, follow);
    return;
  }
  // A draw without an image is a rectangle of its source size, filled with its color. Every corner takes the same white pixel.
  const gmx::AtlasImage blank{image.layer, {0, 0, draw.source.width, draw.source.height}, {0, 0}, {draw.source.width, draw.source.height}};
  const auto first = vertices.size();
  appendQuad(vertices, draw, viewOrigin, viewSize, blank, follow);
  for (auto& vertex : std::span(vertices).subspan(first)) {
    vertex.texel = {static_cast<f32>(image.place.x) + 0.5F, static_cast<f32>(image.place.y) + 0.5F};
  }
}

}
