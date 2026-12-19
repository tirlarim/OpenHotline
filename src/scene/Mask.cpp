#include "Mask.hpp"

#include <algorithm>
#include <span>

namespace openhotline {
namespace {

constexpr glm::vec2 walk[]{{0, 0}, {0, -1}, {0, -1}, {0, -1}, {0, 0}, {0, 1}, {0, 1}, {0, 1}, {0, 0}};
constexpr glm::vec2 punch[]{{0, 0}, {0, 0}, {0, -1}, {0, -1}, {0, -1}, {0, 0}, {0, 0}};
constexpr glm::vec2 swing[]{{0, 2}, {0, 0}, {0, -1}, {0, -1}, {0, 0}, {0, 1}, {0, 2}, {0, 2}, {0, 2}};
constexpr glm::vec2 stab[]{{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, -1}, {0, -1}, {0, -1}, {0, -1}, {0, -1}};
constexpr glm::vec2 fistExecution[]{{12, 0}, {11, 0}, {10, 0}, {10, 0}};
constexpr glm::vec2 bluntExecution[]{{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {1, 0}, {1, 0}, {1, 0}, {1, 0}};
constexpr glm::vec2 knifeExecution[]{{8, 1}, {8, 1}, {8, 1}, {8, 0}, {7, 0}, {7, 0}, {7, 0}, {7, 0}, {7, 0}};

std::span<const glm::vec2> offsets(MaskPose pose) {
  switch (pose) {
    case MaskPose::Walk: return walk;
    case MaskPose::Punch: return punch;
    case MaskPose::Swing: return swing;
    case MaskPose::Stab: return stab;
    case MaskPose::FistExecution: return fistExecution;
    case MaskPose::BluntExecution: return bluntExecution;
    case MaskPose::KnifeExecution: return knifeExecution;
  }
  return walk;
}

}

glm::vec2 maskOffset(MaskPose pose, usize frame) {
  const auto positions = offsets(pose);
  return positions[std::min(frame, positions.size() - 1)];
}

}
