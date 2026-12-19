#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

namespace openhotline {

// The player animations with their own mask positions in scrUpdateMaskPos.
enum class MaskPose { Walk, Punch, Swing, Stab, FistExecution, BluntExecution, KnifeExecution };

// Where the mask sits on the body in one animation frame, before the body is turned or mirrored.
glm::vec2 maskOffset(MaskPose pose, usize frame);

}
