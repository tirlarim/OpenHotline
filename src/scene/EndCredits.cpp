#include "EndCredits.hpp"

#include "Angles.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"

#include <glm/common.hpp>

#include <array>
#include <cmath>
#include <ranges>
#include <string_view>

namespace openhotline {
namespace {

using namespace gm;

struct Page {
  std::string_view topic;
  std::string_view name;
};

// The official translations keep all of this in English.
constexpr std::array pages{
    Page{"Game Designed By", "Jonatan Soderstrom\n& Dennis Wedin"}, Page{"Lead Artist", "Dennis Wedin"}, Page{"Additional Graphics", "Jonatan Soderstrom"},
    Page{"Programmer", "Jonatan Soderstrom"}, Page{"Additional Programming", "Oscar Dragen"}, Page{"Sound Effects", "Jordan Fehr"}, Page{"MAC Version", "Leon Arnott"},
    Page{"Music by", "Sun Araw"}, Page{"Music by", "Coconuts"}, Page{"Music by", "M.O.O.N."}, Page{"Music by", "Jasper Byrne"}, Page{"Music by", "El Huervo"},
    Page{"Music by", "Perturbator"}, Page{"Music by", "Scattle"}, Page{"Music by", "Elliott Berlin"}, Page{"Music by", "Eirik Suhrke"}};

constexpr std::string_view list =
    "Published by\nDevolver Digital\n\nGraeme Struthers\nNigel Lowrie\nRick Stults\nMike Wilson\nHarry Miller\nStephanie Tinsley-Schopp\nKirk Johnson\nWill Elliott\n\n\n\n\n"
    "Special Thanks to:\n\nTim W\nVille Krumlinde\nJeff Roberts\nJan Willem Nijman\nRami Ismail\nEdmund McMillen\nTommy Refenes\nNigel Lowrie\nFork Parker\nNiklas Akerblad\n"
    "Mats Ek\nKert Gartner\nPeter Rasmusson\nMartin Svensson\nMarkus Larsson\nLinda Parlesten\nNicolas Winding Refn\nIkiki\nFriends and family\nDerek Yu & Andy Hull\n\n\n\n\n\n"
    "Game Testers\n\nJan Willem Nijman\nRami Ismail\nEdmund McMillen\nTommy Refenes\nJasper Byrne\nLeon Arnott\nNigel Lowrie\nMichael Todd\nConnor\nFranklin\nJukio Kallio\n"
    "Piet Piet\nXion\nthernz\nBenjamin Pettengil\nAndy\nLazrool\nSheldon Ketterer\nherror\nZaratustra\nAnna Anthropy\nCharlie\nRich Edwards\nIan Snyder\nRobert Yang\nZaphos\n"
    "Terry Cavanagh\nJake Elliott\nTroshinsky\nDaniel Benmergui\nStephen Lavelle\npsysal\nBennett Foddy\nJonathan Whiting\nrandomnine\n\n\n\n\n\n\n\nTHE END";

constexpr i32 pageDuration = 320;
constexpr i32 fadeLimit = 180;
constexpr usize blotCount = 24;
constexpr f32 lastBlotFrame = 28;
constexpr f32 barHeight = 60;
// The list rolls by one pixel in six steps and stops when its last line is in the middle.
constexpr f32 rollSpeed = 1.0F / 6;
constexpr f32 restingPlace = 128;
// The picture of the blots is three times as fine as the view of GMX. A wider view stretches it.
constexpr i32 trailScale = 3;
constexpr glm::ivec2 trailSize{480 * trailScale, 270 * trailScale};

void appendLines(std::vector<SpriteDraw>& draws, const Font& font, std::string_view text, glm::vec2 top, u32 color, f32 low, f32 high) {
  const auto height = lineHeight(font);
  for (const auto line : std::views::split(text, '\n')) {
    if (top.y > low - height && top.y < high) appendText(draws, font, std::string_view(line), {.anchor = top, .alignment = {0.5F, 0}}, color);
    top.y += height;
  }
}

}

EndCredits::EndCredits(EndCreditsArt art)
    : art_(std::move(art)), listHeight_(lineHeight(art_.list) * static_cast<f32>(std::ranges::count(list, '\n') + 1)) {
  for (usize index = 0; index < blotCount; ++index) {
    blots_.push_back(makeBlot());
    blots_.back().frame = below(27);
  }
}

f32 EndCredits::below(f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random_); }

EndCredits::Blot EndCredits::makeBlot() {
  return {.position = {below(1), below(1)}, .angle = below(360), .scale = 0.7F + below(0.4F), .growth = below(0.02F), .frame = 0, .speed = 0.2F + below(0.1F),
          .drift = 0.2F * directionVector(below(360)), .yellow = below(1)};
}

bool EndCredits::rolledOut() const { return rolled_ >= listHeight_ + restingPlace; }

f32 EndCredits::volume() const { return leaving_ ? static_cast<f32>(fadeSteps_) / fadeLimit : 1; }

void EndCredits::step(bool pressed) {
  ++steps_;
  flicker_ = below(0.05F);
  previousFade_ = fadeSteps_;
  fadeSteps_ = leaving_ ? std::max(0, fadeSteps_ - 5) : std::min(fadeLimit, fadeSteps_ + 10);
  if (pressed && rolledOut()) leave();
  for (auto& blot : blots_) {
    blot.angle += 0.1F - below(0.2F);
    blot.scale += blot.growth;
    blot.frame += blot.speed;
    blot.position += blot.drift / glm::vec2(480, 270);
    blot.yellow = below(1);
    if (blot.frame >= lastBlotFrame) blot = makeBlot();
  }

  if (--wait_ == 0) {
    wait_ = pageDuration;
    fades_ = true;
    const bool last = page_ + 1 == pages.size();
    topicFades_ = last || pages[page_ + 1].topic != pages[page_].topic;
    rolls_ = rolls_ || last;
  }
  constexpr f32 fadeSpeed = 0.01F;
  if (!fades_) {
    topicAlpha_ = std::min(1.0F, topicAlpha_ + fadeSpeed);
    nameAlpha_ = std::min(1.0F, nameAlpha_ + fadeSpeed);
  } else {
    if (topicFades_) topicAlpha_ = std::max(0.0F, topicAlpha_ - fadeSpeed);
    nameAlpha_ = std::max(0.0F, nameAlpha_ - fadeSpeed);
    if (nameAlpha_ == 0 && page_ + 1 < pages.size()) {
      ++page_;
      fades_ = topicFades_ = false;
    }
  }
  previousRolled_ = rolled_;
  if (rolls_ && !rolledOut()) rolled_ += rollSpeed;
}

GmxScene EndCredits::scene(f32 amount, f32 visibleWidth) const {
  GmxScene scene{.camera = {0, 0, std::max(480, static_cast<i32>(std::ceil(visibleWidth - 0.01F))), 270}, .vignette = viewVignette};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const auto middle = view.x * 0.5F;
  const auto dir = (static_cast<f32>(steps_) + amount - 1) * 2;
  auto& draws = scene.draws;

  auto sky = filledRectangle({0, barHeight}, {view.x, view.y - barHeight}, pack(black));
  const auto night = [&](f32 speed) { return pack(glm::mix(black, navy, 0.1F + 0.1F * cosine(dir * speed))); };
  const auto glow = pack(glm::mix(maroon, red, 0.4F + 0.3F * cosine(dir * 0.76F) + flicker_));
  sky.corners = std::array{night(0.5F), night(2), glow, glow};
  draws.push_back(std::move(sky));

  const auto angle = rolls_ && topicAlpha_ <= 0.05F ? 0.0F : 2 * cosine((rolls_ ? static_cast<f32>(pages.size()) * pageDuration * 2 : dir) * 0.2F);
  const auto tint = glm::mix(glm::mix(fuchsia, aqua, 0.5F + 0.5F * cosine(dir * 0.4F)), glm::mix(yellow, lime, 0.5F + 0.5F * cosine(dir)), 0.5F + 0.5F * cosine(dir * 0.1F));
  scene.trail = PictureTrail{.size = trailSize, .draws = {}, .step = static_cast<u64>(steps_), .place = draws.size(),
                             .angle = angle, .color = pack(tint, 0.4F)};
  for (const auto& blot : blots_) {
    auto pose = art_.blot[std::min(static_cast<usize>(blot.frame), art_.blot.size() - 1)];
    pose.position = blot.position * glm::vec2(trailSize);
    pose.rotation = blot.angle;
    pose.scale = glm::vec2(blot.scale * trailScale);
    pose.color = pack(glm::mix(white, yellow, blot.yellow));
    scene.trail->draws.push_back(std::move(pose));
  }

  const auto back = glm::mix(yellow, orange, 0.5F + 0.5F * cosine(dir));
  const auto front = glm::mix(lime, aqua, 0.5F + 0.5F * cosine(dir * 1.24F));
  std::vector<SpriteDraw> words;
  if (topicAlpha_ > 0) {
    const auto topic = pages[page_].topic;
    const glm::vec2 place{middle, view.y * 0.3F + 12};
    appendText(words, art_.topic, topic, {.anchor = place + glm::vec2(2), .alignment = {0.5F, 0}}, pack(back, topicAlpha_));
    appendText(words, art_.topic, topic, {.anchor = place, .alignment = {0.5F, 0}}, pack(front, topicAlpha_));
  }
  // Twelve copies of the name come together from both sides.
  constexpr i32 layers = 12;
  for (i32 layer = 0; layer < layers && nameAlpha_ > 0; ++layer) {
    const auto level = static_cast<f32>(layer);
    const auto spread = (1 - nameAlpha_) * (60 + level * 4) * (layer % 2 == 1 ? 1.0F : -1.0F);
    const auto color = glm::mix(glm::mix(teal, aqua, 0.5F + 0.5F * cosine(dir)), glm::mix(fuchsia, white, 0.5F + 0.5F * cosine(dir * 1.72F)), level / layers);
    appendLines(words, art_.name, pages[page_].name, {middle + 6 - level + spread, view.y * 0.4F + 18 - level}, pack(color, nameAlpha_), 0, view.y);
  }
  if (rolls_) {
    const glm::vec2 top{middle, view.y - glm::mix(previousRolled_, rolled_, amount)};
    for (const auto& [offset, color] : {std::pair{1.0F, back}, std::pair{0.0F, front}}) {
      appendLines(words, art_.list, list, top + glm::vec2(offset), pack(color), 0, view.y);
    }
  }
  const auto first = draws.size();
  appendOutlined(draws, std::move(words));
  turn(std::span(draws).subspan(first), view * 0.5F, angle);
  appendBars(draws, view, barHeight);
  const auto fade = 1 - glm::mix(static_cast<f32>(previousFade_), static_cast<f32>(fadeSteps_), amount) / fadeLimit;
  if (fade > 0) draws.push_back(screenFade(leaving_ ? -fade : fade, view));
  return scene;
}

}
