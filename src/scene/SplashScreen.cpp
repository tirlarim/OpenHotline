#include "SplashScreen.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"
#include <glm/common.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace oh {
namespace {

using namespace gm;

// The step in which the logo of the publisher begins to fade out.
constexpr i32 publisherDuration = 110;

// The steps of the studio. The two halves of the face meet, the speakers have their full size, the splash is complete
// and noise covers everything.
constexpr i32 meeting = 16;
constexpr i32 speakersGrow = meeting + 15;
constexpr i32 speakersReady = meeting + 35;
constexpr i32 splashReady = speakersReady + 12;
constexpr i32 noiseStart = meeting + 148;
constexpr i32 studioDuration = noiseStart + 20;

struct Cue {
  i32 step;
  Sound sound;
};

constexpr std::array cues{Cue{meeting, Sound::Splash}, Cue{meeting, Sound::IntroShells}, Cue{meeting + 29, Sound::IntroWave},
                          Cue{speakersReady, Sound::IntroLogo}, Cue{noiseStart, Sound::Noise}};

// The frame of an animation that stops at its last picture.
const SpriteDraw& still(std::span<const SpriteDraw> frames, f32 index) {
  return frames[std::min(static_cast<usize>(std::max(0.0F, index)), frames.size() - 1)];
}

}

std::span<const Sound> SplashScreen::allSounds() {
  static constexpr auto all = [] {
    std::array<Sound, cues.size()> sounds{};
    std::ranges::transform(cues, sounds.begin(), &Cue::sound);
    return sounds;
  }();
  return all;
}

bool SplashScreen::step(const MenuInput& input) {
  ++steps_;
  sounds_.clear();
  const bool skips = input.confirm || input.back || input.click;
  return logo_ == Logo::Publisher ? stepPublisher(skips) : stepStudio(skips);
}

bool SplashScreen::stepPublisher(bool skips) {
  if (leaving_ && fade_ >= 1) {
    logo_ = Logo::Studio;
    steps_ = 0;
    return false;
  }
  leaving_ = leaving_ || skips || steps_ >= publisherDuration;
  previousFade_ = fade_;
  fade_ = leaving_ ? std::min(1.0F, fade_ + 1.0F / 18) : std::max(0.0F, fade_ - 1.0F / 36);
  return false;
}

bool SplashScreen::stepStudio(bool skips) {
  std::uniform_real_distribution<f32> share(-1, 1);
  tremble_ = {share(random_), share(random_)};
  for (const auto& cue : cues) {
    if (cue.step == steps_) sounds_.push_back(cue.sound);
  }
  return skips || steps_ > studioDuration;
}

void SplashScreen::append(std::vector<SpriteDraw>& draws, const SplashArt& art, glm::vec2 view, f32 amount) const {
  if (logo_ == Logo::Publisher) appendPublisher(draws, art, view, amount);
  else appendStudio(draws, art, view, amount);
}

void SplashScreen::appendPublisher(std::vector<SpriteDraw>& draws, const SplashArt& art, glm::vec2 view, f32 amount) const {
  // The color of the paper around the logo.
  draws.push_back(filledRectangle({0, 0}, view, 0xffdeeaea));
  auto logo = art.publisher;
  logo.source = {1, 1, logo.source.width - 2, logo.source.height - 2};
  logo.origin -= 1.0F;
  logo.position = view * 0.5F;
  logo.scale = glm::vec2(1.0F / 3);
  logo.smooth = true;
  draws.push_back(std::move(logo));
  const auto fade = glm::mix(previousFade_, fade_, amount);
  if (fade > 0) draws.push_back(screenFade(leaving_ ? -fade : fade, view));
  appendBars(draws, view, 15);
}

void SplashScreen::appendStudio(std::vector<SpriteDraw>& draws, const SplashArt& art, glm::vec2 fullView, f32 amount) const {
  // This room has a view of half the size, so every pixel is twice as large.
  constexpr f32 zoom = 2;
  const auto view = fullView / zoom;
  const auto middle = view * 0.5F;
  const auto first = draws.size();
  const auto now = std::max(0.0F, static_cast<f32>(steps_) + amount - 1);
  const auto since = [&](i32 step) { return now - static_cast<f32>(step); };
  const auto place = [&](SpriteDraw picture, glm::vec2 offset, glm::vec2 scale = {1, 1}, f32 angle = 0, glm::vec3 color = white) {
    picture.position = middle + offset;
    picture.scale = scale;
    picture.rotation = angle;
    picture.color = pack(color);
    draws.push_back(std::move(picture));
  };
  const auto outlined = [&](const SpriteDraw& picture, glm::vec2 offset, glm::vec3 color = white) {
    for (const auto edge : {glm::vec2{-1, 0}, glm::vec2{1, 0}, glm::vec2{0, 1}, glm::vec2{0, -1}}) place(picture, offset + edge, {1, 1}, 0, black);
    place(picture, offset, {1, 1}, 0, color);
  };

  const auto dir = phase_ + now * 0.25F;
  const auto sky = glm::mix(black, glm::mix(glm::mix(fuchsia, aqua, 0.5F + 0.5F * cosine(dir * 3.12F)), red, 0.125F - 0.125F * sine(dir * 1.73F)),
                            0.75F - 0.25F * sine(dir * 1.73F));
  draws.push_back(filledRectangle({0, 0}, view, pack(sky), Gradient{pack(black), false}));
  appendBars(draws, view, 7.5F);

  if (steps_ < meeting) {
    const glm::vec2 apart{256 - 16 * now, 0};
    place(art.halves[0], apart);
    place(art.halves[1], -apart);
  } else {
    const auto size = std::min(since(meeting) * 0.03F, 1.0F);
    const auto spin = static_cast<usize>(steps_ / 5);
    for (usize index = 0; index < 4; ++index) {
      const auto number = static_cast<f32>(index);
      for (const auto side : {-1.0F, 1.0F}) {
        place(art.bullet[(spin + index * 3) % art.bullet.size()], glm::vec2(side, 1) * 3.0F * number * size,
              glm::vec2((1 + number * 0.1F) * size), -side * (15 + number * 25 * size));
      }
    }
    // The wave rises behind the speakers and then bursts into drops.
    if (steps_ > speakersReady && steps_ < splashReady) outlined(art.wave[static_cast<usize>(splashReady - steps_)], {0, 0});
    if (steps_ >= splashReady) place(still(art.spray, static_cast<f32>(steps_ - splashReady + 1) * 0.5F), {0, 0});
    if (const auto speaker = std::clamp(since(speakersGrow) * 0.05F, 0.0F, 1.0F); speaker > 0) {
      for (const auto side : {-1.0F, 1.0F}) place(art.speaker, {side * speaker * 4, 10}, {-side * speaker, speaker}, -side * speaker * 12);
    }
    const auto flash = std::max(0.0F, 7.5F - static_cast<f32>(steps_ - meeting) * 0.5F);
    outlined(still(art.face, flash), tremble_ * flash * 0.25F);
  }
  if (steps_ >= speakersReady) {
    const auto written = static_cast<f32>(steps_ - speakersReady + 1);
    place(still(art.name, written * 0.25F), {0, 29});
    const auto games = std::min(written * 0.7F, 37.8F);
    outlined(still(art.games, games), {0, 41}, glm::mix(white, red, games / 38));
  }
  if (steps_ >= noiseStart) {
    appendTiles(draws, art.noise[static_cast<usize>(steps_ / 2) % art.noise.size()], view);
    appendBars(draws, view, 7.5F);
  }

  for (auto& draw : std::span(draws).subspan(first)) {
    draw.position *= zoom;
    draw.scale *= zoom;
  }
}

}
