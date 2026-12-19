#pragma once

#include <types/types.h>

namespace openhotline {

// Frames the CPU may encode ahead of the GPU. Command allocators and every buffer
// that the CPU rewrites each frame come in this many slots.
inline constexpr usize maxFramesInFlight = 3;

}
