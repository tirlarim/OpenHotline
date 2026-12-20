#pragma once
#include <types/types.h>
#include <glm/vec2.hpp>
#include <array>
#include <bitset>
#include <string_view>

namespace oh {

// Masks are numbered like the frames of the GMX mask sprites. Russell, the last one, is exclusive
// to the console versions, and GMX has no pictures of him.
inline constexpr i32 maskCount = 26;
// For a chapter without a reward.
inline constexpr i32 noMask = -1;
inline constexpr i32 richardMask = 0;
inline constexpr i32 rasmusMask = 1;
inline constexpr i32 tonyMask = 2;
inline constexpr i32 aubreyMask = 3;
inline constexpr i32 donJuanMask = 4;
inline constexpr i32 grahamMask = 5;
inline constexpr i32 dennisMask = 6;
inline constexpr i32 georgeMask = 7;
inline constexpr i32 tedMask = 8;
inline constexpr i32 rufusMask = 9;
inline constexpr i32 ramiMask = 10;
inline constexpr i32 willemMask = 11;
inline constexpr i32 peterMask = 12;
inline constexpr i32 zackMask = 13;
inline constexpr i32 oscarMask = 14;
inline constexpr i32 rickMask = 15;
inline constexpr i32 brandonMask = 16;
inline constexpr i32 charlieMask = 17;
inline constexpr i32 louieMask = 18;
inline constexpr i32 philMask = 19;
inline constexpr i32 nigelMask = 20;
inline constexpr i32 earlMask = 21;
inline constexpr i32 jonesMask = 22;
inline constexpr i32 carlMask = 23;
inline constexpr i32 jakeMask = 24;
inline constexpr i32 richterMask = 25;

// The fixed names for the saved progress. The names for the screen are in MaskInfo.
inline constexpr std::array<std::string_view, maskCount> maskNames{
    "richard", "rasmus", "tony", "aubrey", "don-juan", "graham", "dennis", "george", "ted", "rufus", "rami", "willem", "peter",
    "zack", "oscar", "rick", "brandon", "charlie", "louie", "phil", "nigel", "earl", "jones", "carl", "jake", "richter"};
static_assert(maskNames[rasmusMask] == "rasmus" && maskNames[richterMask] == "richter");

// The masks that the player owns, by mask number.
using UnlockedMasks = std::bitset<maskCount>;

struct MaskInfo {
  std::string_view name;
  std::string_view description;
};
MaskInfo maskInfo(i32 mask);

// The player animations with their own mask positions in scrUpdateMaskPos.
enum class MaskPose { Walk, Punch, Swing, Stab, Shoot, Burst, Aim, FistExecution, BluntExecution, KnifeExecution, PotExecution, SplinterExecution, ProducerFinish, Throat, Snap, Still, ClimbDown, ClimbUp, ClimbOut, Ledge, ClimbOver, BikerFinish, DrillExecution, OwnerFinish, Strangle, KnifeWalk, KnifeThrow, Choke };

// Where the mask sits on the body in one animation frame, before the body is turned or mirrored.
glm::vec2 maskOffset(MaskPose pose, usize frame);

}
