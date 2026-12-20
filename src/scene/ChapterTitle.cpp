#include "ChapterTitle.hpp"

#include "Film.hpp"
#include "Palette.hpp"
#include "Rooms.hpp"
#include "ScreenFade.hpp"
#include "Texts.hpp"

#include <glm/common.hpp>

#include <string_view>

namespace oh {
using namespace gm;
namespace {

const std::vector<std::string>& tipsOf(Chapter chapter) {
  return chapter == Chapter::Trauma ? texts().trauma_tips : withBiker(chapterInfo(chapter).mission) ? texts().biker_tips : texts().tips;
}

}

ChapterTitle::ChapterTitle(ChapterTitleArt art, Chapter chapter) : art_(std::move(art)), chapter_(chapter) {
  tip_ = random_() % tipsOf(chapter).size();
  flicker_.resize(splitLetters(chapterText(chapter).title).size());
}

void ChapterTitle::step() {
  ++steps_;
  previousFade_ = fade_;
  fade_ = steps_ > duration ? std::min(1.0F, fade_ + 1.0F / 36) : std::max(0.0F, fade_ - 1.0F / 18);
  for (auto& value : flicker_) value = std::uniform_real_distribution<f32>(0, 1)(random_);
}

GmxScene ChapterTitle::scene(f32 amount, f32 visibleWidth) const {
  GmxScene scene{.camera = {0, 0, std::max(480, static_cast<i32>(std::ceil(visibleWidth - 0.01F))), 270}, .vignette = viewVignette};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const std::string_view number = chapterText(chapter_).opening;
  const std::string_view title = chapterText(chapter_).title;
  const auto middle = view.x * 0.5F;
  auto& draws = scene.draws;
  const auto time = static_cast<f32>(steps_) + amount - 1;
  // objMCLevelTitle: the biker rides faster through a bright evening, and his title is purple.
  const bool biker = withBiker(chapterInfo(chapter_).mission);
  const auto dir = 90 + time * (biker ? 0.65F : 0.25F);
  const auto sky = glm::mix(black, glm::mix(glm::mix(purple, teal, 0.5F + 0.5F * cosine(dir * 3.12F)), maroon, 0.125F - 0.125F * sine(dir * 1.73F)),
                            0.25F - 0.25F * sine(dir * 1.73F));
  const bool trauma = chapter_ == Chapter::Trauma;
  if (trauma) {
    const auto flame = glm::mix(glm::mix(red, orange, 0.5F + 0.5F * cosine(dir * 3.12F)), maroon, 0.125F - 0.125F * sine(dir * 1.73F));
    draws.push_back(filledRectangle({0, 54}, {view.x, view.y - 64}, pack(glm::mix(yellow, flame, 0.4F - 0.4F * sine(dir * 24))),
                                    Gradient{pack(glm::mix(yellow, white, 0.7F + 0.3F * cosine(dir * 3))), false}));
  } else if (biker) {
    const auto evening = glm::mix(white, glm::mix(glm::mix(aqua, teal, 0.5F + 0.5F * cosine(dir * 3.12F)), blue, 0.125F - 0.125F * sine(dir * 1.73F)),
                                  0.5F - 0.5F * sine(dir * 1.73F));
    draws.push_back(filledRectangle({0, 54}, {view.x, view.y - 64}, pack(evening), Gradient{pack(black), false}));
  } else {
    draws.push_back(filledRectangle({0, 54}, {view.x, view.y - 64}, pack(sky), Gradient{pack(black), false}));
  }
  if (biker) street_.append(draws, art_.city, view, time, -7, -13);
  else street_.append(draws, art_.city, view, time, trauma ? -1.5F : -1);

  // A light moves along the words from the left. Each letter burns in its light and cools down behind it.
  const auto light = -192 + 3 * time;
  std::vector<SpriteDraw> words;
  const auto center = glm::vec2(middle, 128);
  const auto line = [&](glm::vec2 offset, f32 level) {
    appendText(words, art_.number, number, {.anchor = center + offset, .alignment = {0.5F, 0.5F}}, pack(glm::mix(white, black, level)));
  };
  line({1, -35}, 0.5F - 0.5F * sine(light * 2));
  line({0, -36}, 0.5F + 0.5F * cosine(light * 2));
  const auto& font = art_.title.covering(title);
  auto x = -textWidth(font, title) * 0.5F;
  const auto letters = splitLetters(title);
  for (usize index = 0; index < letters.size(); ++index) {
    const auto letter = letters[index];
    const auto place = center.x + x;
    // The light of GMX starts at the edge of its own view.
    const auto distance = light + center.x - 240 - place;
    const auto glow = std::round(15 - std::abs(distance) * 0.1F);
    const auto passed = distance > 0;
    x += textWidth(font, letter);
    if (!passed && glow < 1) continue;
    const auto direction = glm::degrees(std::atan2(64.0F, -distance));
    const auto flicker = flicker_[index];
    const auto ember = trauma ? glm::mix(aqua, teal, flicker) : biker ? glm::mix(purple, fuchsia, flicker) : glm::mix(orange, maroon, flicker);
    const auto dark = glm::mix(trauma ? glm::mix(teal, blue, flicker) : glm::mix(black, maroon, flicker),
                               trauma ? glm::mix(teal, aqua, 1 - flicker) : biker ? glm::mix(purple, fuchsia, 1 - flicker) : glm::mix(red, orange, 1 - flicker),
                               (0.5F - 0.5F * cosine((place - center.x) * 0.25F - light * 1.5F)) * (biker ? 0.5F : 1));
    const auto cooled = std::clamp((distance - 140) / 3 * 0.025F, 0.0F, 1.0F);
    for (f32 layer = 0; layer < std::max(1.0F, glow); ++layer) {
      const auto color = glow > 1 ? glm::mix(trauma ? white : biker ? fuchsia : orange, trauma ? aqua : white, layer / 15) : glm::mix(ember, dark, cooled);
      appendText(words, font, letter, {.anchor = glm::vec2(place, center.y) + layer * glm::vec2(cosine(direction), -sine(direction)),
                                             .alignment = {0, 0.5F}}, pack(color));
    }
  }
  const auto first = draws.size();
  appendOutlined(draws, std::move(words));
  turn(std::span(draws).subspan(first), view * 0.5F, -3 * sine(dir * 3.33F));

  draws.push_back(filledRectangle({0, 0}, {view.x, 55}, pack(black)));
  draws.push_back(filledRectangle({0, view.y - 65}, view, pack(black)));
  std::vector<SpriteDraw> tip;
  appendText(tip, art_.tip, tipsOf(chapter_)[tip_], {.anchor = {middle, view.y - 58}, .alignment = {0.5F, 0.5F}}, pack(darkGray));
  appendOutlined(draws, std::move(tip));
  const auto fade = glm::mix(previousFade_, fade_, amount);
  if (fade > 0) draws.push_back(screenFade(steps_ > duration ? -fade : fade, view));
  return scene;
}

}
