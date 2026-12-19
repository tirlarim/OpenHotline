#include "TitleScreen.hpp"

#include "Film.hpp"
#include "Palette.hpp"

#include <glm/common.hpp>

#include <array>
#include <string_view>

namespace openhotline {
namespace {

using namespace gm;

// GMX also offers leaderboards and options.
constexpr std::array<std::string_view, 3> labels{"START GAME", "CONTINUE", "EXIT GAME"};

}

TitleScreen::TitleScreen(TitleChoice selected) : selected_(selected) {
  std::mt19937 random{std::random_device{}()};
  phase_ = std::uniform_real_distribution<f32>(0, 10'000)(random);
}

std::optional<TitleChoice> TitleScreen::step(const MenuInput& input) {
  ++steps_;
  palms_.step();
  if (reveal_ < 180) reveal_ += reveal_ < 90 ? 5 : 2;
  constexpr auto count = static_cast<i32>(labels.size());
  selected_ = static_cast<TitleChoice>((static_cast<i32>(selected_) + press_.step(input.direction.y) + count) % count);
  if (input.back) {
    selected_ = TitleChoice::Exit;
    return selected_;
  }
  return input.confirm ? std::optional(selected_) : std::nullopt;
}

void TitleScreen::append(std::vector<SpriteDraw>& draws, const TitleArt& art, glm::vec2 view, f32 amount) const {
  const auto dir = phase_ + (static_cast<f32>(steps_) + amount - 1) * 0.25F;
  const auto middle = view * 0.5F;
  const auto first = draws.size();

  const auto sky = glm::mix(black, glm::mix(glm::mix(fuchsia, aqua, 0.5F + 0.5F * cosine(dir * 3.12F)), red, 0.125F - 0.125F * sine(dir * 1.73F)),
                            0.75F - 0.25F * sine(dir * 1.73F));
  draws.push_back(filledRectangle({-20, -20}, view + 20.0F, pack(sky), Gradient{pack(black), false}));
  const auto glow = glm::mix(glm::mix(glm::mix(blue, red, 0.5F + 0.5F * cosine(dir * 3.12F)), yellow, 0.125F - 0.125F * sine(dir * 1.73F)),
                             glm::mix(white, fuchsia, 0.5F + 0.3F * cosine(dir)), 0.5F + 0.5F * cosine(dir * 2.33F));
  palms_.append(draws, art.palms, {middle.x, view.y * 0.7F}, 320, glow, amount);

  std::vector<SpriteDraw> sprites;
  const glm::vec2 center{middle.x, view.y / 3 - 12};
  for (usize index = 0; index < labels.size(); ++index) {
    const glm::vec2 anchor{center.x, center.y + 66 + static_cast<f32>(index) * 20};
    const auto label = [&](glm::vec2 shift, glm::vec3 color) {
      appendText(sprites, art.menu, labels[index], {.anchor = anchor + shift, .alignment = {0.5F, 0.5F}}, pack(color));
    };
    if (index == static_cast<usize>(selected_)) {
      const auto length = std::lround(6 + 5 * cosine(dir * 10));
      for (i32 layer = 0; layer < length; ++layer) {
        const auto level = static_cast<f32>(layer);
        label({level, 0}, glm::mix(fuchsia, white, level * 0.085F));
      }
    } else {
      label({1, 1}, glm::mix(white, aqua, 0.5F + 0.5F * cosine(dir * 10)));
      label({0, 0}, glm::mix(white, aqua, 0.5F - 0.5F * cosine(dir * 10)));
    }
  }

  const auto logo = [&](usize frame, glm::vec2 offset, glm::vec3 color) {
    auto pose = art.logo.at(frame);
    pose.position = center + offset;
    pose.rotation = -5 * sine(dir * 4);
    pose.color = pack(color);
    sprites.push_back(std::move(pose));
  };
  if (reveal_ > 90) {
    const auto back = glm::mix(fuchsia, aqua, std::abs(cosine(reveal_)));
    const auto letters = std::max(1.0F, 40 * cosine(dir * 12));
    const auto layers = std::lround(1 + (reveal_ - 90) * 0.4F);
    for (i32 layer = 0; layer < layers; ++layer) {
      const auto level = static_cast<f32>(layer);
      const auto offset = level * 0.25F * glm::vec2(cosine(dir * 4), -sine(dir * 4));
      logo(0, offset, glm::mix(fuchsia, back, level * 0.025F));
      if (level < letters) logo(1, offset, glm::mix(red, white, level * 0.025F));
    }
  } else {
    logo(0, {0, 0}, fuchsia);
  }
  appendOutlined(draws, std::move(sprites));

  turn(std::span(draws).subspan(first), middle, -3 * sine(dir * 3.33F));
  appendBars(draws, view, 15);
}

}
