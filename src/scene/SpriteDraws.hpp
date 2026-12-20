#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <vector>

// What the scenes and the biker draw again and again.
namespace oh {

// An animation stays on its last frame when it is over.
const SpriteDraw& frameAt(const std::vector<SpriteDraw>& frames, f32 frame);
// The shadow lies a little to the side.
void appendWithShadow(std::vector<SpriteDraw>& draws, SpriteDraw pose, glm::vec2 shift = {1, 1});
// The same for somebody who stands at this place.
void appendFigure(std::vector<SpriteDraw>& draws, SpriteDraw pose, glm::vec2 position, f32 direction);

}
