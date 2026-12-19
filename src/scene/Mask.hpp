#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

#include <bitset>
#include <string_view>

namespace openhotline {

// Masks are numbered like the frames of the GMX mask sprites. Russell, the last one, is exclusive
// to the console versions, and GMX has no pictures of him.
inline constexpr i32 maskCount = 26;
inline constexpr i32 richardMask = 0;
inline constexpr i32 rasmusMask = 1;
inline constexpr i32 tonyMask = 2;
// The masks with frames for pulling them on.
inline constexpr i32 wearableMasks = 3;

// The masks that the player owns, by mask number.
using UnlockedMasks = std::bitset<maskCount>;

struct MaskInfo {
  std::string_view name;
  std::string_view description;
};
MaskInfo maskInfo(i32 mask);

// The player animations with their own mask positions in scrUpdateMaskPos.
enum class MaskPose { Walk, Punch, Swing, Stab, Shoot, Burst, Aim, FistExecution, BluntExecution, KnifeExecution, PotExecution, Throat, Snap };

// Where the mask sits on the body in one animation frame, before the body is turned or mirrored.
glm::vec2 maskOffset(MaskPose pose, usize frame);

}
