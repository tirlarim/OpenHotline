#pragma once

#include "GmxScene.hpp"
#include "RoomId.hpp"
#include "Text.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>
#include <vector>

namespace oh {

// The date on a black screen. The room appears behind it later.
class DateTitle {
public:
  void show() { steps_ = 0; }
  void clear() { steps_.reset(); }
  void step();
  bool shown() const { return steps_.has_value(); }
  // The room is still hidden.
  bool black() const;
  // How much of the room is hidden, from 0 to 1.
  std::optional<f32> fade() const;
  void append(std::vector<SpriteDraw>& draws, RoomId room, const Font& font, glm::vec2 viewSize) const;

private:
  std::optional<i32> steps_;
};

}
