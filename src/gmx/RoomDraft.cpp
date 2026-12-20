#include "RoomDraft.hpp"

namespace oh::gmx {

std::vector<SpriteDraw> RoomDraft::placed(const RoomInstance& instance, std::string_view sprite, i32 depth, std::optional<f32> angle) const {
  auto frames = resources.animation(sprite, depth);
  for (auto& frame : frames) {
    frame.position = instance.draw.position;
    frame.rotation = angle.value_or(instance.draw.rotation);
  }
  return frames;
}

}
