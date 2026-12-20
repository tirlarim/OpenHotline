#pragma once
#include <types/types.h>

namespace oh {

// Frames the CPU may encode ahead of the GPU. Command allocators and every buffer
// that the CPU rewrites each frame come in this many slots.
inline constexpr usize maxFramesInFlight = 3;

// Position in time of one rendered frame.
// The encode functions of the renderers take a frame slot below maxFramesInFlight. The caller first waits until the GPU
// has finished the last frame of that slot. Destroying a renderer requires that all frames are finished.
struct FrameTime {
  usize slot;
  // Counts 60 Hz steps. Random flicker changes once per step, so it does not speed up with the display.
  u64 step;
};

}
