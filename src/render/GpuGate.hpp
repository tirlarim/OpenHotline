#pragma once
#include <types/types.h>
#import <Metal/Metal.h>
#include <chrono>

namespace oh {

// The way to the GPU, and the way out of the program. The graphics driver of macOS 27.2 brings the whole Mac down when a
// program ends while a thread of Metal is still inside the driver. docs/macos-workarounds.md tells more.
//
// So every device comes from here, every submission goes through here, and nobody takes a residency set off a queue: what
// lasts as long as the queue stays on it, and everything else is named in each command buffer.

// The GPU of this system, or nil. From the first call on, the program ends only after Metal has left the driver.
id<MTLDevice> openDevice();
// For a set that lasts as long as the queue.
void keepResident(id<MTL4CommandQueue> queue, id<MTLResidencySet> residency);
// Sets the event to the value when the GPU has finished. A drawable is shown after that.
void submit(id<MTL4CommandQueue> queue, id<MTL4CommandBuffer> commands, id<MTLSharedEvent> finished, u64 value, id<MTLDrawable> drawable = nil);
void submit(id<MTL4CommandQueue> queue, id<MTL4CommandBuffer> commands, MTL4CommitFeedbackHandler feedback);

// Waits until no other thread of the program is inside the kernel, except for those that sleep there until somebody wakes
// them. Returns false if some still were there after the longest time.
[[nodiscard]] bool waitUntilOthersLeftTheKernel(std::chrono::milliseconds longest);

}
