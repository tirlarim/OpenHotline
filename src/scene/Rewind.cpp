#include "Rewind.hpp"

#include "Film.hpp"
#include "Palette.hpp"
#include "Texts.hpp"

#include <glm/common.hpp>

#include <array>
#include <cmath>

namespace oh {
using namespace gm;
namespace {

constexpr i32 firstMonth = 5;
constexpr i32 firstDay = 13;

std::string dateText(i32 month, i32 day) {
  const auto& words = *texts().rewind;
  // First, second and third, and an ending for all the others.
  const bool teen = day / 10 == 1;
  const auto ending = teen || day % 10 == 0 || day % 10 > 3 ? usize{3} : static_cast<usize>(day % 10 - 1);
  return withValue(withValue(withValue(words.date, "month", words.months.at(static_cast<usize>(month - firstMonth))), "day", day), "ending", words.endings.at(ending));
}

}

Rewind::Rewind(RewindArt art) : art_(std::move(art)) {}

void Rewind::step() {
  ++steps_;
  noise_ = static_cast<u32>(random_());
  const bool runs = steps_ > playAt && !stopped();
  tear_ = runs ? std::min(1.0F, tear_ + 0.0125F) : std::max(0.0F, tear_ - 0.05F);
  if (!runs || (month_ == firstMonth && day_ == firstDay)) return;
  if (wait_ > 0) {
    --wait_;
    return;
  }
  longestWait_ = std::max(1.0F, longestWait_ - 0.15F);
  wait_ = static_cast<i32>(std::ceil(longestWait_));
  if (--day_ > 0) return;
  --month_;
  // June has 31 days in the source.
  day_ = month_ == 6 ? 30 : 31;
}

GmxScene Rewind::scene(f32, f32 visibleWidth) const {
  GmxScene scene{.camera = {0, 0, std::max(480, static_cast<i32>(std::ceil(visibleWidth - 0.01F))), 270}, .vignette = {}};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  auto& draws = scene.draws;
  draws.push_back(filledRectangle({0, 0}, view, pack(black)));
  std::minstd_rand random(noise_);
  random.discard(2);
  const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random); };

  const auto appears = std::min(1.0F, static_cast<f32>(steps_) / 60);
  const std::array<std::string, 2> lines{dateText(month_, day_), texts().city};
  const auto date = [&](glm::vec2 shift, glm::vec3 color, f32 alpha) {
    for (usize index = 0; index < lines.size(); ++index) {
      const auto y = view.y * 0.5F + (static_cast<f32>(index) - 0.5F) * lineHeight(art_.date);
      appendText(draws, art_.date, lines[index], {.anchor = glm::vec2(view.x * 0.5F, y) + shift, .alignment = {0.5F, 0.5F}}, pack(color, alpha));
    }
  };
  // The old pictures of the date shine through while the tape runs.
  for (i32 ghost = 0; tear_ > 0 && ghost < 3; ++ghost) date({below(6) - 3, below(4) - 2}, gray, 0.25F * tear_);
  const auto shake = tear_ * glm::vec2(below(2) - 1, below(2) - 1);
  date(glm::vec2(1) + shake, gray * appears, 1);
  date(shake, glm::mix(white, lightGray, below(1) * tear_) * appears, 1);

  if (tear_ == 0) return scene;
  const auto gap = 30 - tear_ * 30;
  for (const bool lower : {false, true}) {
    const auto y = lower ? view.y * 0.65F - below(6) + gap : view.y * 0.35F + below(6) - gap;
    // GMX has forty of them in its own view.
    const auto count = static_cast<i32>(view.x / 12);
    for (i32 index = 0; index < count; ++index) {
      auto streak = art_.streaks[static_cast<usize>(below(static_cast<f32>(art_.streaks.size()))) % art_.streaks.size()];
      streak.position = {below(view.x), y};
      streak.color = pack(white * below(1), (0.5F + below(0.5F)) * tear_);
      draws.push_back(std::move(streak));
    }
  }
  return scene;
}

}
