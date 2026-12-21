#pragma once
#include "scene/GmxScene.hpp"
#include <types/types.h>
#include <functional>
#include <vector>

namespace oh::gmx {

// The smallest notch, gap and piece of a precise mask that the shape keeps, in pixels. A body of the game is 8 to 16 pixels
// wide, so smaller ones only make it jitter along the edge.
inline constexpr i32 smallestDetail = 4;

// The boxes in the image that collide like a precise GameMaker mask: the pixels inside the mask for which opaque is true.
// A notch or a gap that no square of smallestDetail pixels fits into is filled, and so is a hole that opens to no side. A
// piece of fewer pixels than such a square is left out. Rows that differ by up to two pixels at their ends become one box
// over both. The list is empty if the mask is the whole shape.
std::vector<PixelRect> maskShape(PixelRect mask, const std::function<bool(i32 x, i32 y)>& opaque);

}
