#include "Mask.hpp"

#include "Texts.hpp"

#include <algorithm>
#include <span>

namespace openhotline {
namespace {

constexpr glm::vec2 walk[]{{0, 0}, {0, -1}, {0, -1}, {0, -1}, {0, 0}, {0, 1}, {0, 1}, {0, 1}, {0, 0}};
constexpr glm::vec2 punch[]{{0, 0}, {0, 0}, {0, -1}, {0, -1}, {0, -1}, {0, 0}, {0, 0}};
constexpr glm::vec2 swing[]{{0, 2}, {0, 0}, {0, -1}, {0, -1}, {0, 0}, {0, 1}, {0, 2}, {0, 2}, {0, 2}};
constexpr glm::vec2 stab[]{{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}};
constexpr glm::vec2 shoot[]{{0, -1}, {0, -1}, {0, -1}, {0, 0}};
constexpr glm::vec2 burst[]{{0, -1}, {0, 0}};
constexpr glm::vec2 aim[]{{0, 1}, {0, 0}, {0, 0}};
constexpr glm::vec2 fistExecution[]{{12, 0}, {11, 0}, {10, 0}, {10, 0}};
constexpr glm::vec2 bluntExecution[]{{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}};
constexpr glm::vec2 knifeExecution[]{{8, 1}, {8, 1}, {8, 1}, {8, 0}, {7, 0}, {7, 0}, {7, 0}, {7, 0}, {7, 0}};

constexpr glm::vec2 potExecution[]{{12, 0}, {12, -2}};
constexpr glm::vec2 splinterExecution[]{{-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0},
                                        {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {0, 0}};
constexpr glm::vec2 producerFinish[]{{12, 0}, {13, 0}, {15, 0}, {15, 0}, {15, 0}, {15, 0}, {15, 0}, {15, 0}, {15, 0}, {15, 0},
                                     {15, 0}, {15, 0}, {15, 0}, {16, 0}, {16, 0}, {16, 0}, {16, 0}, {15, 0}};
constexpr glm::vec2 throat[]{{-6, 0}};
constexpr glm::vec2 snap[]{{8, 0}, {8, 0}, {8, 1}, {8, 1}, {8, 1}, {8, 1}, {8, -1}};

constexpr glm::vec2 still[]{{0, 0}};
constexpr glm::vec2 climbDown[]{{0, 0}, {-3, -1}, {-1, -1}, {0, -1}, {2, -1}, {3, -1}, {1, -1}, {-3, -1}};
constexpr glm::vec2 climbUp[]{{0, 0}, {-1, 0}, {0, 0}, {1, 0}, {-2, 0}};
constexpr glm::vec2 climbOut[]{{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {2, 0}, {4, 0}, {7, 0}, {7, 0}, {9, 0}, {9, 0}, {11, 0}, {12, 0}, {20, 0}, {20, 0}, {19, 0}};
constexpr glm::vec2 ledge[]{{19, 0}, {19, -1}, {19, -1}, {19, -2}, {19, -3}, {19, -3}};
constexpr glm::vec2 climbOver[]{{19, 0}, {19, 0}, {23, 3}, {26, 9}, {26, 9}, {26, 10}, {26, 14}, {26, 14}, {26, 26}, {26, 26}, {26, 29}, {26, 34}};
constexpr glm::vec2 bikerFinish[]{{0, 0}, {0, 0}, {0, 0}, {0, -2}, {0, -2}, {0, -2}, {0, -2}, {0, -2}, {0, -2}, {0, -2}, {0, -2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}};

constexpr glm::vec2 drillExecution[]{{9, 0}, {9, 0}, {9, 0}, {9, -1}, {9, 0}, {9, -1}, {9, 0}, {9, -1}, {9, 0}, {9, -1},
                                     {9, 0}, {9, -1}, {9, 0}, {9, -1}, {9, 0}, {9, -1}, {9, 0}};

constexpr glm::vec2 ownerFinish[]{{10, 0}, {10, 0}, {10, 0}, {10, 1}, {10, 1}, {10, 0}, {10, 0}, {10, 0}, {10, -1}, {10, -1},
                                  {10, 0}, {10, 0}, {10, 0}, {10, 1}, {10, 1}, {10, 0}, {10, 0}, {10, 0}, {10, -1}, {10, -1},
                                  {10, 0}, {10, 0}, {10, 0}, {10, 1}, {10, 1}, {10, 0}, {10, 0}, {10, 0}, {10, -1}, {10, -1},
                                  {10, 0}, {10, 0}, {10, 0}, {10, 1}, {10, 1}, {10, 0}, {10, 0}, {10, 0}, {10, -1}, {10, -1},
                                  {10, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0}, {12, 0}, {10, 0}, {10, 0},
                                  {10, 0}, {10, 0}, {10, 0}, {10, 0}, {12, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0},
                                  {10, 0}, {12, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0}, {10, 0},
                                  {10, 0}, {10, 0}, {10, 0}, {10, 0}, {12, 0}, {10, 0}};
constexpr glm::vec2 strangle[]{{8, 0}, {8, 0}, {8, 0}, {8, 0}, {8, 0}, {8, 0}, {8, 0}, {8, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0},
                               {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0},
                               {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {9, 0}, {8, 0}};
constexpr glm::vec2 knifeWalk[]{{0, 0}, {0, 1}, {0, 1}, {0, 1}, {0, 0}, {0, -1}, {0, -1}, {0, -1}};
constexpr glm::vec2 knifeThrow[]{{0, 0}, {0, -1}, {0, -1}, {0, 0}};
constexpr glm::vec2 choke[]{{8, 0}, {7, 0}, {6, 0}, {6, 0}, {8, 0}, {7, 0}, {6, 0}, {6, 0}, {8, 0}, {7, 0}, {6, 0}, {6, -1}, {6, 0}, {6, 1}, {6, 0}, {6, 0}, {6, -1},
                            {6, 0}, {6, 1}, {6, 0}, {6, 0}, {8, 0}, {7, 0}, {6, 0}, {6, 0}, {8, 0}, {7, 0}, {6, 0}};

std::span<const glm::vec2> offsets(MaskPose pose) {
  switch (pose) {
    case MaskPose::Walk: return walk;
    case MaskPose::Punch: return punch;
    case MaskPose::Swing: return swing;
    case MaskPose::Stab: return stab;
    case MaskPose::Shoot: return shoot;
    case MaskPose::Burst: return burst;
    case MaskPose::Aim: return aim;
    case MaskPose::FistExecution: return fistExecution;
    case MaskPose::BluntExecution: return bluntExecution;
    case MaskPose::KnifeExecution: return knifeExecution;
    case MaskPose::PotExecution: return potExecution;
    case MaskPose::SplinterExecution: return splinterExecution;
    case MaskPose::ProducerFinish: return producerFinish;
    case MaskPose::Throat: return throat;
    case MaskPose::Snap: return snap;
    case MaskPose::Still: return still;
    case MaskPose::ClimbDown: return climbDown;
    case MaskPose::ClimbUp: return climbUp;
    case MaskPose::ClimbOut: return climbOut;
    case MaskPose::Ledge: return ledge;
    case MaskPose::ClimbOver: return climbOver;
    case MaskPose::BikerFinish: return bikerFinish;
    case MaskPose::DrillExecution: return drillExecution;
    case MaskPose::OwnerFinish: return ownerFinish;
    case MaskPose::Strangle: return strangle;
    case MaskPose::KnifeWalk: return knifeWalk;
    case MaskPose::KnifeThrow: return knifeThrow;
    case MaskPose::Choke: return choke;
  }
  return walk;
}

}

MaskInfo maskInfo(i32 mask) {
  const auto& words = *texts().masks[static_cast<usize>(std::clamp(mask, 0, maskCount - 1))];
  return {words.name, words.description};
}

glm::vec2 maskOffset(MaskPose pose, usize frame) {
  const auto positions = offsets(pose);
  return positions[std::min(frame, positions.size() - 1)];
}

}
