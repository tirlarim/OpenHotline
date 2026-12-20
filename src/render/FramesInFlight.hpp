#pragma once

#include <types/types.h>

namespace oh {

// Frames the CPU may encode ahead of the GPU. Command allocators and every buffer
// that the CPU rewrites each frame come in this many slots.
inline constexpr usize maxFramesInFlight = 3;

}
