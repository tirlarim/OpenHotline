#include "DateTitle.hpp"

#include "Chapter.hpp"
#include "Texts.hpp"

#include <glm/ext/scalar_constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace oh {
namespace {

// scrShowDate shows the date on black, and the room fades in over the next three seconds.
constexpr i32 dateHold = 100;
constexpr i32 dateFadeSteps = 180;

}

void DateTitle::step() {
  if (steps_ && ++*steps_ >= dateHold + dateFadeSteps) steps_.reset();
}

bool DateTitle::black() const { return steps_ && *steps_ < dateHold; }

std::optional<f32> DateTitle::fade() const {
  if (!steps_) return std::nullopt;
  return 1 - std::clamp(static_cast<f32>(*steps_ - dateHold) / dateFadeSteps, 0.0F, 1.0F);
}

void DateTitle::append(std::vector<SpriteDraw>& draws, RoomId room, const Font& font, glm::vec2 viewSize) const {
  if (!steps_) return;
  const auto steps = static_cast<f32>(*steps_);
  const auto alpha = std::min(steps / 60, 0.5F - 0.5F * std::cos(*fade() * glm::pi<f32>()));
  const std::array<std::string_view, 2> lines{chapterText(chapterOf(room)).date, texts().city};
  for (usize index = 0; index < lines.size(); ++index) {
    const auto y = viewSize.y * 0.5F + (static_cast<f32>(index) - 0.5F) * lineHeight(font);
    const auto line = [&](f32 offset, u32 level) {
      const auto color = (static_cast<u32>(std::lround(alpha * 255)) << 24) | level * 0x010101;
      appendText(draws, font, lines[index], {.anchor = {viewSize.x * 0.5F + offset, y + offset}, .alignment = {0.5F, 0.5F}}, color);
    };
    line(1, 0x80);
    line(0, 0xff);
  }
}

}
