#include "Film.hpp"
#include "Palette.hpp"
#include <glm/mat2x2.hpp>
#include <algorithm>
#include <cmath>
#include <iterator>

namespace oh {

PixelRect fullCamera(glm::vec2 visible) {
  const auto pixels = [](f32 length, i32 least) { return std::max(least, static_cast<i32>(std::ceil(length - 0.01F))); };
  return {0, 0, pixels(visible.x, 480), pixels(visible.y, 270)};
}

PixelRect wideCamera(glm::vec2 visible) { return fullCamera({visible.x, 0}); }

SpriteDraw filledRectangle(glm::vec2 first, glm::vec2 last, u32 color, std::optional<Gradient> gradient) {
  return {.texture = solidTexture, .source = {0, 0, 1, 1}, .position = first, .scale = last - first, .color = color,
          .gradient = gradient};
}

void appendOutlined(std::vector<SpriteDraw>& draws, std::vector<SpriteDraw> sprites) {
  draws.reserve(draws.size() + sprites.size() * 5);
  for (auto& sprite : sprites) sprite.surface = true;
  for (const auto offset : {glm::vec2{-1, 0}, glm::vec2{1, 0}, glm::vec2{0, 1}, glm::vec2{0, -1}}) {
    for (auto sprite : sprites) {
      sprite.position += offset;
      sprite.color = gm::pack(gm::black);
      draws.push_back(std::move(sprite));
    }
  }
  std::ranges::move(sprites, std::back_inserter(draws));
}

void turn(std::span<SpriteDraw> draws, glm::vec2 center, f32 degrees) {
  const auto c = gm::cosine(degrees);
  const auto s = gm::sine(degrees);
  const glm::mat2 rotation(c, -s, s, c);
  for (auto& draw : draws) {
    draw.position = center + rotation * (draw.position - center);
    draw.rotation += degrees;
  }
}

void appendBars(std::vector<SpriteDraw>& draws, glm::vec2 view, f32 height) {
  for (const auto top : {0.0F, view.y - height}) {
    draws.push_back(filledRectangle({0, top}, {view.x, top + height}, gm::pack(gm::black)));
  }
}

void appendTiles(std::vector<SpriteDraw>& draws, const SpriteDraw& picture, glm::vec2 viewSize) {
  const glm::vec2 size{picture.source.width, picture.source.height};
  for (f32 y = 0; y < viewSize.y; y += size.y) {
    for (f32 x = 0; x < viewSize.x; x += size.x) {
      auto& tile = draws.emplace_back(picture);
      // Only the part inside of the view.
      const auto part = glm::min(size, glm::ceil(viewSize) - glm::vec2(x, y));
      tile.source = {0, 0, static_cast<i32>(part.x), static_cast<i32>(part.y)};
      tile.position = {x, y};
    }
  }
}

}
