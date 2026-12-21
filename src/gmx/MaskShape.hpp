#pragma once
#include "scene/GmxScene.hpp"
#include <types/types.h>
#include <functional>
#include <vector>

namespace oh::gmx {

// What a shape keeps of a precise mask, in pixels. The bodies of the game are 8 to 16 pixels wide, so they do not reach into a
// narrower notch, and smaller details would only make them jitter along the edge.
inline constexpr i32 smallestOpening = 8;
inline constexpr i32 smallestPiece = 16;
inline constexpr i32 largestStep = 3;

// The boxes in the image that collide like a precise GameMaker mask: the pixels inside the mask for which opaque is true.
// A piece of fewer than smallestPiece pixels is left out. A notch or a gap that no square of smallestOpening pixels fits
// into is filled, and so is a hole that opens to no side. Rows whose ends differ by up to largestStep pixels become one box
// over all of them. The list is empty if the mask is the whole shape.
std::vector<PixelRect> maskShape(PixelRect mask, const std::function<bool(i32 x, i32 y)>& opaque);

}
