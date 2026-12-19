#include "Results.hpp"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <cmath>

namespace openhotline {
namespace {

constexpr auto pink = 0xffdb97ffU;
constexpr auto yellow = 0xff8cffffU;
constexpr auto mint = 0xff8dffb0U;
constexpr auto white = 0xfff5ffffU;
constexpr glm::vec3 magenta{1, 0, 1};
constexpr glm::vec3 purple{0.5F, 0, 0.5F};
constexpr glm::vec3 red{1, 0, 0};
constexpr glm::vec3 maroon{0.5F, 0, 0};
constexpr glm::vec3 gold{1, 1, 0};
constexpr glm::vec3 orange{1, 0.5F, 0};
constexpr glm::vec3 cream{1, 1, 1};
constexpr glm::vec3 teal{0, 0.5F, 0.5F};
constexpr glm::vec3 aqua{0, 1, 1};

float sine(float angle) { return std::sin(glm::radians(angle)); }
float cosine(float angle) { return std::cos(glm::radians(angle)); }
float wave(float angle) { return 0.5F + 0.5F * sine(angle); }

std::uint32_t tint(glm::vec3 rgb) {
  rgb = glm::clamp(rgb, 0.0F, 1.0F);
  return 0xff000000U | static_cast<std::uint32_t>(std::lround(rgb.r * 255)) |
         (static_cast<std::uint32_t>(std::lround(rgb.g * 255)) << 8) |
         (static_cast<std::uint32_t>(std::lround(rgb.b * 255)) << 16);
}

void rectangle(GmxScene& scene, glm::vec2 position, glm::vec2 size, std::uint32_t color) {
  scene.draws.push_back({{}, {0, 0, 1, 1}, position, {}, size, 0, color});
}

void band(GmxScene& scene, int first, int end, glm::vec3 top, glm::vec3 bottom) {
  for (int y = first; y < end; ++y) {
    const auto fraction = static_cast<float>(y - first) / static_cast<float>(end - first);
    rectangle(scene, {0, static_cast<float>(y)}, {static_cast<float>(scene.camera.width), 1},
              tint(glm::mix(top, bottom, fraction)));
  }
}

glm::vec3 sunset(float phase) {
  const auto sky = glm::mix(magenta, red, 0.5F + 0.5F * cosine(phase * 3.12F));
  const auto accent = sine(phase * 1.73F);
  return glm::mix(gold, glm::mix(sky, maroon, 0.125F - 0.125F * accent), 0.5F - 0.5F * accent);
}

glm::vec2 rotated(glm::vec2 offset, float angle) {
  return {offset.x * cosine(angle) + offset.y * sine(angle),
          -offset.x * sine(angle) + offset.y * cosine(angle)};
}

float advance(const ResultsArt::Font& font, std::string_view value) {
  float width = 0;
  for (const char letter : value) width += font.glyphs.at(letter).advance;
  return width;
}

void scoreText(GmxScene& scene, const ResultsArt::Font& font, std::string_view value, glm::vec2 anchor,
               glm::vec2 scale, glm::vec2 alignment, std::uint32_t color, float angle = 0, bool outlined = true) {
  const auto height = static_cast<float>(font.glyphs.at(' ').source.height);
  const float cursor = -advance(font, value) * alignment.x;
  const auto layer = [&](glm::vec2 offset, std::uint32_t tintValue) {
    auto x = cursor;
    for (const char letter : value) {
      const auto& glyph = font.glyphs.at(letter);
      if (letter != ' ') {
        const auto origin = glm::vec2(-x - glyph.offset, height * alignment.y);
        scene.draws.push_back({font.texture, glyph.source, anchor + offset, origin, scale, angle, tintValue});
      }
      x += glyph.advance;
    }
  };
  if (outlined) {
    for (const auto offset : {glm::vec2{-1, 0}, glm::vec2{1, 0}, glm::vec2{0, -1}, glm::vec2{0, 1}}) {
      layer(offset, 0xff000000);
    }
  }
  layer({}, color);
}

void finishFilmFrame(GmxScene& scene, float fade) {
  const int width = scene.camera.width;
  const int height = scene.camera.height;
  const auto fullWidth = static_cast<float>(width);
  // The GMX uses a subtractive vignette. Use a fixed midpoint of its radius and color ranges.
  scene.vignette = SceneVignette{fullWidth * 0.6F + 12.0F, tint(glm::mix(glm::vec3{0, 0, 0.5F}, aqua, 0.375F))};
  for (int y = 1; y < height; y += 2) {
    rectangle(scene, {0, static_cast<float>(y)}, {fullWidth, 1}, 0x0e000000);
  }
  if (fade == 0) return;
  const auto amount = 180.0F * (1 - std::abs(fade));
  const auto level = 0.5F + 0.5F * cosine(amount);
  const auto left = tint(glm::mix(aqua, cream, level) * level);
  const auto edge = std::abs(sine(amount));
  const auto right = amount <= 90 ? 0xffffffff : tint(glm::mix(magenta, cream, edge) * edge);
  scene.draws.push_back({{}, {0, 0, width, height}, {}, {}, {1, 1}, 0, fade > 0 ? left : right, 0,
                         ShadowGradient{fade > 0 ? right : left, true}});
}

void text(GmxScene& scene, const ResultsArt::Font& font, std::string_view label, glm::vec2 anchor,
          float scale, float alignment, std::uint32_t tint) {
  float advance = 0;
  for (const char letter : label) advance += font.glyphs.at(letter).advance;
  auto cursor = anchor - glm::vec2(advance * scale * alignment, 0);
  for (const char letter : label) {
    const auto& glyph = font.glyphs.at(letter);
    if (letter != ' ') {
      const auto position = cursor + glm::vec2(glyph.offset * scale, 0);
      scene.draws.push_back({font.texture, glyph.source, position + glm::vec2(1, 1), {},
                             {scale, scale}, 0, 0xff000000});
      scene.draws.push_back({font.texture, glyph.source, position, {}, {scale, scale}, 0, tint});
    }
    cursor.x += glyph.advance * scale;
  }
}

}

GmxScene ResultsScreen::scene(float fade) const {
  GmxScene scene{art_.view, 0xff2b55ed};
  const auto width = static_cast<float>(scene.camera.width);
  const auto height = static_cast<float>(scene.camera.height);
  const auto center = width * 0.5F;
  const auto shade = [&](int top, int bottom, std::uint32_t start, std::uint32_t end) {
    scene.draws.push_back({{}, {0, 0, scene.camera.width, bottom - top}, {0, static_cast<float>(top)},
                           {}, {1, 1}, 0, start, 0, ShadowGradient{end, false}});
  };
  const auto label = [&](const char* font, std::string_view value, glm::vec2 position,
                         float scale, float alignment, std::uint32_t color) {
    text(scene, art_.fonts.at(font), value, position, scale, alignment, color);
  };
  const auto points = [&](std::string_view value, glm::vec2 position, float scale, float alignment, std::uint32_t color) {
    label("fntPointShow", value, position, scale, alignment, color);
  };
  const auto steps = static_cast<float>(pageTicks_);
  const auto phase = steps * 0.25F;
  const auto sky = sunset(phase);
  const glm::vec3 skyTop{15.0F / 255, 0, 0};
  const glm::vec2 middle{center, height * 0.5F};
  const auto cameraAngle = -2 * sine(phase * 2.33F);
  const auto screenPosition = [&](glm::vec2 position) { return middle + rotated(position - middle, cameraAngle); };
  const auto filmedText = [&](const char* font, std::string_view value, glm::vec2 position,
                              glm::vec2 scale, glm::vec2 alignment, std::uint32_t color,
                              float swing = 0.0F, bool outlined = true) {
    scoreText(scene, art_.fonts.at(font), value, screenPosition(position), scale, alignment, color,
              cameraAngle + swing, outlined);
  };
  const auto ground = [&] {
    shade(220, 231, 0xffc4c4c4, 0xff000000);
  };
  std::string_view prompt;
  if (page_ == ResultsPage::Score) {
    scene.clearColor = 0xff000000;
    band(scene, 40, 231, skyTop, sky);
    ground();
    constexpr std::array scales{0.82F, 0.98F, 0.88F, 0.76F, 0.94F};
    for (std::size_t index = 0; index < scales.size(); ++index) {
      const auto scale = scales[index];
      const auto speed = scale * scale * scale * 3;
      const auto x = std::fmod(steps * speed + static_cast<float>(index) * 121 + 115, width + 230) - 130;
      const auto frame = std::clamp(static_cast<int>(std::lround(9 - x * 9 / width)), 0, 9);
      auto building = art_.scoreBuildings[static_cast<std::size_t>(frame)];
      building.position = {x, 80 - scale * 32};
      building.scale.x = scale;
      building.color = 0xff000000;
      scene.draws.push_back(std::move(building));
    }
    for (std::size_t index = 0; index < 5; ++index) {
      const auto travel = width / 4 * static_cast<float>(index) + steps * 8 + 60;
      const auto lap = static_cast<std::size_t>(travel / (width + 120));
      auto palm = art_.palms[(index + lap * 5) % art_.palms.size()];
      palm.position = {std::fmod(travel, width + 120) - 60, height + 65};
      palm.color = 0xff000000;
      scene.draws.push_back(std::move(palm));
    }
    if (totalTicks_ > 0) {
      const auto factor = static_cast<float>(totalTicks_) / totalRevealSteps;
      for (int stripe = 0; stripe < 9; ++stripe) {
        const auto phaseOffset = static_cast<float>(stripe);
        const auto start = 100 + 32 * cosine(phase * 16 + phaseOffset * 90) * factor;
        const auto brightness = 0.5F + 0.4F * cosine(180 - factor * 180) +
                                0.1F * cosine(phase * 16 + phaseOffset * 90);
        const auto y = height - 82 + phaseOffset * 5;
        scene.draws.push_back({{}, {0, 0, 1, 1}, {start, y}, {}, {width - start, 3}, 0, 0xff000000, 0,
                               ShadowGradient{tint(glm::vec3(brightness)), true}});
      }
    }
    shade(231, scene.camera.height, 0xffffffff, 0xffffffff);
    constexpr std::array names{"KILLINGS:", "BOLDNESS:", "COMBOS:", "TIME BONUS:", "FLEXIBILITY:", "MOBILITY:"};
    const auto visible = std::min(names.size(), row_ + 1);
    for (std::size_t index = 0; index < visible; ++index) {
      const auto i = static_cast<float>(index);
      const auto rowEntrance = index == row_ ? static_cast<float>(rowEntrance_) : 180.0F;
      const auto copies = 1 + static_cast<int>(std::lround(std::abs(15 * sine(rowEntrance))));
      const auto y = 64 + i * 16;
      const auto x = 60 + advance(art_.fonts.at("fntPointShow"), names[index]) * 0.5F;
      const auto front = glm::mix(purple, magenta, wave(phase * 8 + i * 25));
      const auto flare = glm::mix(cream, gold, 0.25F + 0.25F * sine(phase * 12 + i * 25));
      for (int layer = 0; layer < copies; ++layer) {
        const auto layerAngle = static_cast<float>(layer) * (180.0F / 16);
        const auto fan = 45 - 45 * cosine(layerAngle);
        const auto stretch = std::abs(sine(fan));
        const auto lineY = y + (y - height / 2) * 0.25F * sine(fan);
        filmedText("fntPointShow", names[index], {x, lineY}, {1 + 0.25F * stretch, 1 + stretch},
                   {0.5F, 0.5F}, tint(glm::mix(front, flare, 0.5F - 0.5F * cosine(layerAngle))));
      }
      if (rowEntrance >= rowEntranceLimit) {
        const auto value = std::to_string(shown_[index]);
        const auto phaseShift = 0.35F + 0.35F * cosine(phase * 24);
        filmedText("fntPointShow", value, {width - 66, y}, {1, 1}, {1, 0.5F}, tint(teal * (1 - phaseShift)));
        filmedText("fntPointShow", value, {width - 68, y}, {1, 1}, {1, 0.5F}, tint(glm::mix(aqua, teal, phaseShift)), 0, false);
        filmedText("fntPointShow", value, {width - 70, y}, {1, 1}, {1, 0.5F}, 0xffc8ecff, 0, false);
      }
    }
    if (totalTicks_ > 0) {
      const auto value = std::to_string(summary.total()) + "/" + std::to_string(MissionResults::parScore) + "pts";
      const glm::vec3 gradeColor = summary.total() < MissionResults::parScore ? red : glm::vec3(0, 1, 0);
      const auto copies = std::max(1, static_cast<int>(std::lround(11 * cosine(phase * 15))));
      const auto stack = [&](bool outline) {
        for (int layer = 0; layer < copies; ++layer) {
          const auto i = static_cast<float>(layer);
          const auto color = outline ? 0xff000000 : tint(glm::mix(gradeColor, cream, 0.5F - 0.5F * cosine(i * 16)));
          filmedText("fntChapter", value, {center, height - 64}, {0.65F + i * 0.005F, 1 + i * 0.05F},
                     {0.5F, 0.5F}, color, 4 * cosine(phase * 8), outline);
        }
      };
      stack(true);
      stack(false);
      std::string message;
      if (newWeapons_ > 0) message = "NEW WEAPON UNLOCKED!";
      else if (const auto remaining = pointsToNextWeapon()) {
        message = std::to_string(*remaining) + " POINTS UNTIL NEXT WEAPON UNLOCK";
      }
      const auto& font = art_.fonts.at("fntDate");
      scoreText(scene, font, message, {center + 1, height - 23}, {1, 1}, {0.5F, 0},
                tint(glm::mix(orange, gold, wave(phase * 5))));
      scoreText(scene, font, message, {center, height - 24}, {1, 1}, {0.5F, 0},
                tint(glm::mix(gold, orange, wave(phase * 5))), 0, false);
    }
    finishFilmFrame(scene, fade);
    return scene;
  }
  if (page_ == ResultsPage::Complete) {
    shade(40, scene.camera.height - 40, 0xff2b4ed5, 0xff000000);
    for (std::size_t index = 0; index < 5; ++index) {
      auto palm = art_.palms[index % art_.palms.size()];
      palm.position = {std::fmod(width / 4 * static_cast<float>(index) + steps * 8 + 60, width + 120) - 60, height + 65};
      palm.color = 0xff000000;
      scene.draws.push_back(std::move(palm));
    }
    shade(0, 40, 0xffffffff, 0xffffffff);
    shade(scene.camera.height - 40, scene.camera.height, 0xffffffff, 0xffffffff);
    label("fntChapter", "THE METRO", {center, 8}, 0.54F, 0.5F, white);
    label("fntChapter", "CHAPTER COMPLETE", {center, 85}, 0.67F, 0.5F, yellow);
    points("HIGH SCORE " + std::to_string(progress_.highScore), {center, 148}, 0.85F, 0.5F, mint);
    points("CAREER SCORE " + std::to_string(progress_.totalScore), {center, 176}, 0.8F, 0.5F, white);
    prompt = "R REPLAY";
  } else if (page_ == ResultsPage::Details) {
    scene.clearColor = 0xff000000;
    constexpr int horizon = 162;
    constexpr int bottom = 231;
    band(scene, 40, horizon, skyTop, glm::mix(skyTop, sky, 0.64F));
    band(scene, horizon, bottom, sky, skyTop);
    const auto amber = glm::mix(orange, gold, wave(phase * 3));
    const auto glow = glm::mix(sky, amber, 0.5F);
    const auto sunCenter = glm::mix(cream, gold, 0.25F + 0.25F * sine(phase * 2));
    for (int y = horizon - 62; y < horizon; ++y) {
      const auto dy = static_cast<float>(horizon - y);
      const auto outer = std::sqrt(63 * 63 - dy * dy);
      rectangle(scene, {center - outer, static_cast<float>(y)}, {2 * outer, 1}, tint(glow));
      if (dy >= 60) continue;
      const auto inner = std::sqrt(60 * 60 - dy * dy);
      const auto color = glm::mix(sunCenter, amber, dy / 60);
      rectangle(scene, {center - inner, static_cast<float>(y)}, {2 * inner, 1}, tint(color));
    }
    ground();
    for (int layer = 0; layer < 3; ++layer) {
      for (int index = 0; index < 11; ++index) {
        auto house = art_.houses[static_cast<std::size_t>(layer == 0 ? 1 : 0)];
        constexpr std::array speeds{0.666F, 0.333F, 1.0F};
        const auto drift = std::fmod(steps * 0.05F * speeds[static_cast<std::size_t>(layer)], 48.0F);
        house.position = {static_cast<float>(index * 48) - drift, static_cast<float>(horizon - 2 + layer)};
        house.color = tint(glow * (0.25F + 0.25F * static_cast<float>(layer)));
        scene.draws.push_back(std::move(house));
      }
    }
    for (int line = 0; line < 7; ++line) {
      const auto intensity = 0.25F + 0.25F * cosine(phase * 4 + static_cast<float>(line) * 35);
      rectangle(scene, {0, static_cast<float>(12 + line * 3)}, {width, 1}, tint(maroon * intensity));
    }
    filmedText("fntDetails", "LEVEL: \"THE METRO\"", {11, 19}, {1, 1}, {0, 0.5F}, 0xff808080);
    filmedText("fntDetails", "TIME: " + std::to_string(summary.elapsedSteps / 60) + "s",
               {11, 30}, {1, 1}, {0, 0.5F}, 0xff808080);
    filmedText("fntDetails", "HIGHSCORE: " + std::to_string(progress_.highScore), {width - 12, 19},
               {1, 1}, {1, 0.5F}, tint(glm::mix(gold, orange, wave(phase * 10))));
    filmedText("fntDetails", "SCORE: " + std::to_string(summary.total()), {width - 12, 30},
               {1, 1}, {1, 0.5F}, tint(glm::mix(gold, orange, wave(phase * 10))));
    const auto revealed = shownFeats();
    for (std::size_t index = 0; index < std::min<std::size_t>(revealed, 13); ++index) {
      const auto i = static_cast<float>(index);
      const auto color = glm::mix(glm::mix(cream, aqua, wave(steps * 4 + i * 20)), teal, wave(steps * 4 + i * 30));
      filmedText("fntFeats", summary.feats[revealed - 1 - index],
                 {width - 48 + 3 * cosine(steps * 4 + i * 40), 190 - i * 12}, {1, 1}, {1, 0.5F}, tint(color));
    }
    if (revealed < summary.feats.size()) {
      const auto burst = std::abs(sine(static_cast<float>(pageTicks_ % featRevealSteps) * 18));
      for (int layer = 0; layer < 1 + static_cast<int>(burst * 19); ++layer) {
        const auto i = static_cast<float>(layer);
        filmedText("fntChapter", summary.feats[revealed], {width - 45, 214 + i * 0.1F},
                   {0.65F + i * 0.005F, 1 + i * 0.025F}, {1, 0.5F}, tint(glm::mix(orange, cream, burst)));
      }
    } else {
      const auto slide = static_cast<float>(pageTicks_ - static_cast<int>(summary.feats.size()) * featRevealSteps);
      const auto gradeX = std::min(width - 120, -10 + slide * 10);
      filmedText("fntGrading", "GRADE:", {gradeX, 216}, {1, 1}, {1, 0.5F}, tint(glm::mix(gold, cream, wave(steps * 12))));
      if (canContinue()) {
        const auto hit = std::max(0.0F, -1 + 2 * cosine(steps * 4));
        filmedText("fntGrade", summary.grade(), {width - 105, 215}, {0.95F + hit * 0.05F, 0.9F + hit * 0.1F},
                   {0, 0.5F}, tint(glm::mix(red, cream, hit)));
        filmedText("fntDetails", "PLAY STYLE:", {center, 19}, {1, 1}, {0.5F, 0.5F}, 0xff4ae732);
        filmedText("fntDetails", "\"" + std::string(summary.playStyle()) + "\"", {center, 30},
                   {1, 1}, {0.5F, 0.5F}, 0xff4ae732);
        const auto flash = std::clamp(0.75F - (slide - gradeSlideSteps) * 0.1F, 0.0F, 0.75F);
        if (flash > 0) {
          const auto alpha = static_cast<std::uint32_t>(flash * 255);
          rectangle(scene, {}, {width, height}, (alpha << 24) | 0x00ffffff);
        }
      }
    }
    finishFilmFrame(scene, fade);
    return scene;
  } else {
    const bool mask = page_ == ResultsPage::Mask;
    constexpr std::array names{
        "SAMURAI SWORD", "GLASS BOTTLE", "MAGNUM", "MACHETE", "BEER CAN", "SCORPION", "HAMMER", "BRICK",
        "UZI MACHINE GUN", "SLEDGE HAMMER", "NINJA STAR", "DART", "MP5 SUBMACHINE GUN", "FIRE AXE", "SCISSORS", "SILENCED PISTOL"};
    scene.clearColor = mask ? 0xff5e2579 : 0xff4b188a;
    shade(44, 218, 0xff541d69, 0xff130546);
    shade(0, 44, 0xffffffff, 0xffffffff);
    shade(218, 270, 0xffffffff, 0xffffffff);
    label("fntUnlock", mask ? "NEW MASK" : "NEW WEAPON", {center, 7}, 0.87F, 0.5F, pink);
    auto image = mask ? art_.rasmus : art_.weapons.at(static_cast<std::size_t>(weaponIndex() + 7));
    const auto revealSteps = static_cast<float>(mask ? maskRevealSteps : weaponRevealSteps);
    const auto reveal = std::min(1.0F, static_cast<float>(rewardTicks_) / revealSteps);
    image.position = {center, mask ? 136.0F : 121.0F};
    image.scale = glm::vec2(mask ? 1.32F + 0.28F * reveal : 2.12F + 0.68F * reveal);
    image.rotation = mask ? 0 : 25 + std::sin(steps * 0.055F) * 4;
    image.color = rewardRevealed_ ? 0xffffffff : 0xff171019;
    scene.draws.push_back(std::move(image));
    if (rewardRevealed_) {
      const auto name = mask ? std::string_view("RASMUS") : names[static_cast<std::size_t>(weaponIndex())];
      label("fntUnlock", name, {center, 218}, 0.72F, 0.5F, mint);
    }
    if (canContinue()) prompt = rewardRevealed_ ? "LMB CONTINUE" : "LMB REVEAL";
  }
  points(prompt, {center, 249}, 0.6F, 0.5F, white);
  return scene;
}

}
