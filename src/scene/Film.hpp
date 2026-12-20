#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <span>
#include <vector>

// Drawing steps that several full-screen scenes share.
namespace oh {

// A rectangle of one color, or with a gradient to another one.
SpriteDraw filledRectangle(glm::vec2 first, glm::vec2 last, u32 color, std::optional<Gradient> gradient = {});

// Draws the sprites with one black outline around all of them, as GMX does with a surface.
void appendOutlined(std::vector<SpriteDraw>& draws, std::vector<SpriteDraw> sprites);

// Turns finished draws around a point, like the angle of a GMX view.
void turn(std::span<SpriteDraw> draws, glm::vec2 center, f32 degrees);

// Black bars at the top and the bottom.
void appendBars(std::vector<SpriteDraw>& draws, glm::vec2 view, f32 height);

// Covers the view with copies of a picture.
void appendTiles(std::vector<SpriteDraw>& draws, const SpriteDraw& picture, glm::vec2 viewSize);

}
