#include "LastRide.hpp"

#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>
#include <ranges>
#include <string_view>

namespace oh {
namespace {

using namespace gm;

// The official translations keep all of this in English.
constexpr std::string_view list =
    "a game by\n\nDENNATON\n\n\n\ngame design by\n\nJONATAN SODERSTROM\n\n& DENNIS WEDIN\n\n\n\ngraphics artist\n\nDENNIS WEDIN\n\n\n\nadditional graphics\n\n"
    "JONATAN SODERSTROM\n\n\n\nprogrammer\n\nJONATAN SODERSTROM\n\n\n\n\n\nadditional programming\n\nOSCAR DRAGEN\n\n\n\nsound effects\n\nJORDAN FEHR\n\n\n\nmac version\n\n"
    "LEON ARNOTT\n\n\n\n\n\npublished by\n\nDEVOLVER DIGITAL\n\n-----------\n\nGRAEME STRUTHERS\n\nNIGEL LOWRIE\n\nRICK STULTS\n\nMIKE WILSON\n\nHARRY MILLER\n\n"
    "STEPHANIE TINSLEY-SCHOPP\n\nKIRK JOHNSON\n\nWILL ELLIOTT\n\n\n\n\n\nmusic by\n\nSUN ARAW\n\nCOCONUTS\n\nM.O.O.N.\n\nJASPER BYRNE\n\nEL HUERVO\n\nPERTURBATOR\n\nSCATTLE\n\n"
    "ELLIOTT BERLIN\n\nEIRIK SUHRKE\n\n\n\n\n\nspecial thanks to\n\n\n\nTIM W\n\nVILLE KRUMLINDE\n\nJEFF ROBERTS\n\nNIKLAS AKERBLAD\n\nMATS EK\n\nPETER RASMUSSON\n\n"
    "MARTIN SVENSSON\n\nOSCAR DRAGEN\n\nMARKUS LARSSON\n\nLINDA PARLESTEN\n\nNIGEL LOWRIE\n\nJAN WILLEM NIJMAN\n\nRAMI ISMAIL\n\n''GameMaker: Studio 1.4'' port by\n"
    "Pi0h1.com\n\n\n\n\n\n\n\n\n\nTHE END\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\nTHANK YOU FOR PLAYING!";

// The road lies in the upper half of the view, and the list is below it.
constexpr f32 roadHeight = 140;
constexpr f32 listEdge = 10;
// The last words stop so far above the lower edge. With the speed of the source, 0.2, the music ends before that.
constexpr f32 restingPlace = 80;
constexpr f32 listSpeed = 0.215F;
constexpr f32 viewHeight = 270;
constexpr f32 bikePlace = 200;
constexpr f32 bikeStart = -96;
constexpr f32 palmEdge = 48;
constexpr f32 palmLap = 496;

}

LastRide::LastRide(LastRideArt art)
    : art_(std::move(art)), listHeight_(lineHeight(art_.names) * static_cast<f32>(std::ranges::count(list, '\n') + 1)), list_(viewHeight), previousList_(viewHeight) {
  bike_.position = bike_.previous = {bikeStart, art_.lane};
  drift_ = art_.lane - 6 + below(12);
  palm_.position = palm_.previous = {208, 0};
  palm_.angle = below(360);
}

f32 LastRide::below(f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random_); }

bool LastRide::rolledOut() const { return list_ <= viewHeight - restingPlace - listHeight_; }

void LastRide::step(bool pressed) {
  ++steps_;
  if (steps_ > duration || (pressed && rolledOut())) leaving_ = true;
  previousFade_ = fade_;
  fade_ = leaving_ ? std::min(1.0F, fade_ + 1.0F / 36) : std::max(0.0F, fade_ - 1.0F / 90);

  auto& [place, before, angle, frame] = bike_;
  before = place;
  if (leaving_) {
    // The source starts this animation but never moves it on.
    frame = static_cast<f32>(leaveSteps_++) * 0.2F;
    speed_ += 0.5F;
  } else {
    frame = frame < 3.5F ? frame + 0.4F : 0;
    if (!arrived_) {
      speed_ = std::clamp((232 - place.x) * 0.1F, 0.5F, 8.0F);
      arrived_ = place.x >= 232;
    } else if (place.x > bikePlace) {
      speed_ = std::max(-1.0F, speed_ - 0.1F);
    } else {
      speed_ = std::min(0.0F, speed_ + 0.05F);
    }
  }
  if (std::lround(below(32)) == 2) drift_ = art_.lane - 6 + below(12);
  place.x += speed_;
  if (std::abs(drift_ - place.y) > 0.1F) place.y += place.y < drift_ ? 0.1F : -0.1F;

  for (auto& cloud : smoke_) {
    cloud.previous = cloud.position;
    cloud.position.x -= 8;
    cloud.frame += 0.25F;
  }
  std::erase_if(smoke_, [&](const Moving& cloud) { return cloud.frame >= static_cast<f32>(art_.smoke.size()); });
  const auto exhaust = place + glm::vec2(16, 0);
  smoke_.push_back({.position = exhaust, .previous = exhaust, .angle = below(360)});

  palm_.previous = palm_.position;
  palm_.position.x -= 17;
  if (palm_.position.x < -palmEdge) {
    palm_.position += glm::vec2(palmLap + below(200), 0);
    palm_.position.y = -below(32);
    palm_.previous = palm_.position;
    palm_.angle = below(360);
  }
  previousList_ = list_;
  if (arrived_ && !rolledOut()) list_ -= listSpeed;
}

GmxScene LastRide::scene(f32 amount, f32 visibleWidth) const {
  GmxScene scene{.camera = {0, 0, std::max(480, static_cast<i32>(std::ceil(visibleWidth - 0.01F))), static_cast<i32>(viewHeight)}, .vignette = {}};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const auto dir = static_cast<f32>(steps_) + amount - 1;
  auto& draws = scene.draws;
  draws.push_back(filledRectangle({0, 0}, view, pack(black)));

  const auto height = lineHeight(art_.names);
  const auto back = pack(glm::mix(fuchsia, purple, 0.5F + 0.5F * cosine(dir)));
  const auto front = pack(glm::mix(white, aqua, 0.5F + 0.5F * sine(dir)));
  for (const auto& [offset, color] : {std::pair{1.0F, back}, std::pair{0.0F, front}}) {
    auto top = glm::mix(previousList_, list_, amount);
    for (const auto line : std::views::split(list, '\n')) {
      if (top > roadHeight - height && top < view.y) {
        appendText(draws, art_.names, std::string_view(line), {.anchor = {view.x * 0.5F + offset, top + offset}, .alignment = {0.5F, 0}}, color);
      }
      top += height;
    }
  }
  const auto shade = [&](f32 top, f32 bottom, glm::vec3 above, glm::vec3 below) {
    auto rectangle = filledRectangle({0, top}, {view.x, bottom}, pack(above), Gradient{pack(below), false});
    rectangle.subtract = true;
    draws.push_back(std::move(rectangle));
  };
  shade(roadHeight, roadHeight + listEdge, white, black);

  for (const auto& [picture, width, speed] : art_.road) {
    const auto shift = std::fmod(speed * dir, width);
    for (auto x = shift - width; x < view.x; x += width) {
      draws.push_back(picture);
      draws.back().position.x = x;
    }
  }
  // A wide window has more road on both sides. The biker still comes in from its left edge and rides a little left of its middle.
  const auto shift = (view.x - 480) * 0.5F;
  const auto onRoad = [&](const Moving& thing) {
    auto position = glm::mix(thing.previous, thing.position, amount);
    position.x += shift * std::clamp((position.x - bikeStart) / (bikePlace - bikeStart), 0.0F, 1.0F);
    return position;
  };
  const auto append = [&](SpriteDraw pose, glm::vec2 position, f32 angle) {
    pose.position = position + glm::vec2(1);
    pose.rotation = angle;
    auto shadow = pose;
    shadow.color = 0x80000000;
    draws.push_back(std::move(shadow));
    pose.position = position;
    draws.push_back(std::move(pose));
  };
  // make_color_hsv(25,100,150)
  const auto dust = pack(hue(25.0F / 255, 100.0F / 255) * (150.0F / 255));
  for (const auto& cloud : smoke_) {
    auto pose = art_.smoke[std::min(static_cast<usize>(cloud.frame), art_.smoke.size() - 1)];
    pose.position = onRoad(cloud);
    pose.rotation = cloud.angle;
    pose.color = dust;
    draws.push_back(std::move(pose));
  }
  auto crown = glm::mix(palm_.previous, palm_.position, amount);
  crown.x = (crown.x + palmEdge) * (view.x + 2 * palmEdge) / (480 + 2 * palmEdge) - palmEdge;
  append(art_.palm, crown, palm_.angle);
  const auto& frames = leaving_ ? art_.leave : art_.drive;
  append(frames[std::min(static_cast<usize>(bike_.frame), frames.size() - 1)], onRoad(bike_), 0);

  // The light of the evening.
  constexpr glm::vec3 olive{0.5F, 0.5F, 0};
  const auto wave = 0.5F + 0.5F * cosine(dir);
  shade(0, roadHeight, glm::mix(olive, maroon, wave), glm::mix(orange, purple, wave));
  shade(roadHeight - listEdge, roadHeight, black, white);
  const auto fade = glm::mix(previousFade_, fade_, amount);
  if (fade > 0) draws.push_back(screenFade(leaving_ ? -fade : fade, view));
  return scene;
}

}
