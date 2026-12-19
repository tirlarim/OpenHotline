#include "Mask.hpp"

#include <algorithm>
#include <iterator>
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
  }
  return walk;
}

}

MaskInfo maskInfo(i32 mask) {
  static constexpr MaskInfo masks[]{
      {"Richard", ""}, {"Rasmus", "An eye for secrets"}, {"Tony", "Fists of fury"}, {"Aubrey", "More guns"},
      {"Don Juan", "Lethal doors"}, {"Graham", "Walk fast"}, {"Dennis", "Start with knife"}, {"George", "Look further"},
      {"Ted", "Dogs don't attack"}, {"Rufus", "Survive one bullet"}, {"Rami", "Extra ammo"}, {"Willem", "Rip and steal"},
      {"Peter", "Quiet gunshots"}, {"Zack", "Longer combo window"}, {"Oscar", "Darkness"}, {"Rick", "Good shot"},
      {"Brandon", "Walk faster"}, {"Charlie", "More melee weapons"}, {"Louie", "Hard to spot"},
      {"Phil", "French translation"}, {"Nigel", "Reversed controls"}, {"Earl", "Survive two bullets"},
      {"Jones", "More gore"}, {"Carl", "Start with drill"}, {"Jake", "Killing throws"}, {"Richter", "Start with silenced uzi"}};
  static_assert(std::size(masks) == maskCount);
  return masks[static_cast<usize>(std::clamp(mask, 0, maskCount - 1))];
}

glm::vec2 maskOffset(MaskPose pose, usize frame) {
  const auto positions = offsets(pose);
  return positions[std::min(frame, positions.size() - 1)];
}

}
