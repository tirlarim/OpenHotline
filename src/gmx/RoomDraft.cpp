#include "RoomDraft.hpp"

namespace oh::gmx {

std::vector<SpriteDraw> RoomDraft::placed(const RoomInstance& instance, std::string_view sprite, i32 depth) const {
  auto frames = resources.animation(sprite, depth);
  for (auto& frame : frames) {
    frame.position = instance.draw.position;
    frame.rotation = instance.draw.rotation;
  }
  return frames;
}

}
