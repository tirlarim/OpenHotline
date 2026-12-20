#include "SpriteDraws.hpp"

#include <algorithm>
#include <utility>

namespace oh {

const SpriteDraw& frameAt(const std::vector<SpriteDraw>& frames, f32 frame) {
  return frames[std::min(static_cast<usize>(std::max(0.0F, frame)), frames.size() - 1)];
}

void appendWithShadow(std::vector<SpriteDraw>& draws, SpriteDraw pose, glm::vec2 shift) {
  auto shade = pose;
  shade.position += shift;
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(pose));
}

void appendFigure(std::vector<SpriteDraw>& draws, SpriteDraw pose, glm::vec2 position, f32 direction) {
  pose.position = position;
  pose.rotation = direction;
  appendWithShadow(draws, std::move(pose));
}

}
