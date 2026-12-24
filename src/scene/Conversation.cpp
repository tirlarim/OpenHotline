#include "Conversation.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <ranges>
#include <string>

namespace oh {
namespace {

using namespace gm;

constexpr i32 pageDelay = 10;
constexpr i32 skipDelay = 30;
constexpr f32 openBars = 45;
constexpr f32 openPanel = 180;

static_assert(std::tuple_size_v<decltype(HudArt::faces)> == static_cast<usize>(Face::Count));

}

void Conversation::say(const Speech& speech) {
  speech_ = speech;
  page_ = 0;
  talking_ = !speech.pages.empty();
  reload_ = pageDelay;
  skipSteps_ = 0;
}

void Conversation::step(bool advance, bool skip) {
  ++steps_;
  if (!talking_) {
    bars_ = std::max(0.0F, bars_ - 2.5F);
    panel_ = std::max(0.0F, panel_ - 10);
    return;
  }
  bars_ = std::min(openBars, bars_ + 2.5F);
  if (bars_ > closedBars) panel_ = std::min(openPanel, panel_ + 10);

  skipSteps_ = skip ? skipSteps_ + 1 : 0;
  if (skipSteps_ > skipDelay) talking_ = false;
  if (reload_ > 0) {
    --reload_;
    return;
  }
  if (!advance) return;
  if (page_ + 1 < speech_.pages.size()) ++page_;
  else talking_ = false;
  reload_ = pageDelay;
}

const std::string& Conversation::shownPage(std::optional<PadBrand> pad) const {
  return pad && page_ < speech_.gamepadPages.size() ? speech_.gamepadPages[page_] : speech_.pages[page_];
}

void Conversation::appendBars(std::vector<SpriteDraw>& draws, glm::vec2 view, f32 height) {
  draws.push_back(filledRectangle({0, 0}, {view.x, height}, pack(black)));
  draws.push_back(filledRectangle({0, view.y - height * 1.5F}, view, pack(black)));
}

void Conversation::append(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, const Settings& settings,
                          std::optional<glm::vec3> light, std::optional<PadBrand> pad) const {
  const auto phase = static_cast<f32>(steps_);
  appendPanel(draws, art, view, {.width = panel_, .bars = bars_, .face = speech_.face, .frame = speech_.frame.value_or(static_cast<usize>(phase * 0.15F)),
                                 .phase = phase, .light = light});
  if (!talking_ || bars_ < openBars) return;
  appendWords(draws, art, view, shownPage(pad), settings, phase, static_cast<f32>(reload_) / static_cast<f32>(pageDelay), pad);
}

void Conversation::appendPanel(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, const Panel& look) {
  const auto& [width, bars, speaker, frame, phase, light] = look;
  const auto rectangle = [&](glm::vec2 first, glm::vec2 last, u32 color) -> SpriteDraw& {
    return draws.emplace_back(SpriteDraw{.texture = solidTexture, .source = {0, 0, 1, 1}, .position = first,
                                         .scale = last - first, .color = color});
  };

  // The left edge of the panel leans to the right, with a phone cord along it.
  constexpr f32 slant = 70;
  const auto left = view.x - width;
  const auto pulse = 0.5F + 0.25F * cosine(phase * 2);
  if (width > 0) {
    auto& panel = rectangle({left, 0}, view, pack(light.value_or(glm::mix(orange, lime, pulse))));
    panel.gradient = Gradient{pack(light ? black : glm::mix(maroon, navy, pulse)), false};
    panel.slant = std::min(slant, width);
    auto cord = art.phoneLine;
    cord.position = {left, 0};
    cord.rotation = glm::degrees(std::atan2(slant, view.y));
    // Half of its length is enough for the view of GMX. A taller window needs more.
    cord.scale.y = std::max(2.0F, view.y / 150);
    draws.push_back(std::move(cord));
  }

  appendBars(draws, view, bars);

  const auto& face = art.faces[static_cast<usize>(speaker)];
  if (width > 0 && !face.empty()) {
    auto head = face[frame % face.size()];
    const glm::vec2 center{left + 128, view.y * 0.5F};
    const bool person = speaker != Face::Phone && speaker != Face::Letter;
    head.scale = glm::vec2(person ? 1.5F : 1.0F);
    head.rotation = 4 * cosine(phase * 1.67F);
    head.position = center + glm::vec2(2, 3);
    head.color = 0x80000000;
    draws.push_back(head);
    head.position = center;
    head.color = 0xffffffff;
    draws.push_back(std::move(head));
  }
}

void Conversation::appendWords(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, std::string_view words, const Settings& settings, f32 phase, f32 hidden,
                               std::optional<PadBrand> pad) {
  const auto back = pack(glm::mix(glm::mix(maroon, teal, 0.5F + 0.5F * cosine(phase)), black, hidden));
  const auto front = pack(glm::mix(glm::mix(white, yellow, 0.25F - 0.25F * cosine(phase)), black, hidden));
  const auto sway = 0.5F * cosine(phase * 4);
  const auto page = upperCase(withKeys(words, settings, pad));
  const auto layer = [&](glm::vec2 position, u32 color) {
    for (const auto line : std::views::split(page, '\n')) {
      appendText(draws, art.score, std::string_view(line), {.anchor = position}, color);
      position.y += 18;
    }
  };
  layer({17, view.y - 57}, back);
  layer({15.5F - sway, view.y - 58.5F - sway}, front);
}

}
