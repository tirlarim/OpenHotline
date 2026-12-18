#include "Results.hpp"

#include <cmath>

namespace openhotline {
namespace {

constexpr auto pink = 0xffdb97ffU;
constexpr auto yellow = 0xff8cffffU;
constexpr auto mint = 0xff8dffb0U;
constexpr auto white = 0xfff5ffffU;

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

GmxScene ResultsScreen::scene() const {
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
  std::string_view prompt;
  if (page_ == ResultsPage::Score || page_ == ResultsPage::Complete) {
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
    if (page_ == ResultsPage::Score) {
      constexpr std::array names{"KILLINGS", "BOLDNESS", "COMBOS", "TIME BONUS", "FLEXIBILITY", "MOBILITY", "SPECIAL"};
      const auto visible = row_ >= countRows ? names.size() : row_ + 1;
      for (std::size_t index = 0; index < visible; ++index) {
        const auto y = 51 + static_cast<float>(index) * 16;
        const float entrance = row_ < countRows && index == row_ ?
            std::min(1.0F, static_cast<float>(rowEntrance_) / rowEntranceLimit) : 1;
        const float displacedY = y + 10 * (1 - entrance);
        points(names[index], {60, displacedY}, 0.75F + 0.15F * (1 - entrance), 0, pink);
        if (entrance == 1) points(std::to_string(shown_[index]), {width - 70, y}, 0.75F, 1, white);
      }
      if (totalTicks_ > 0) {
        const auto tint = summary.total() >= MissionResults::parScore ? mint : 0xffaaaaff;
        const auto total = std::to_string(summary.total()) + "/" + std::to_string(MissionResults::parScore);
        label("fntChapter", total, {center, 174}, 0.52F + static_cast<float>(totalTicks_) * 0.003F, 0.5F, tint);
        if (newWeapons_ > 0) points("NEW WEAPON UNLOCKED!", {center, 211}, 0.65F, 0.5F, yellow);
        else if (const auto remaining = pointsToNextWeapon()) {
          points(std::to_string(*remaining) + " POINTS UNTIL NEXT WEAPON", {center, 211}, 0.58F, 0.5F, yellow);
        }
      }
      prompt = canContinue() ? "LMB CONTINUE" : "HOLD LMB TO SPEED UP";
    } else {
      label("fntChapter", "CHAPTER COMPLETE", {center, 85}, 0.67F, 0.5F, yellow);
      points("HIGH SCORE " + std::to_string(progress_.highScore), {center, 148}, 0.85F, 0.5F, mint);
      points("CAREER SCORE " + std::to_string(progress_.totalScore), {center, 176}, 0.8F, 0.5F, white);
      prompt = "R REPLAY";
    }
  } else if (page_ == ResultsPage::Details) {
    scene.clearColor = 0xff534be0;
    shade(40, 161, 0xff4f44d6, 0xff11061c);
    shade(161, 230, 0xff121146, 0xff504ace);
    // The source sun ends at the skyline. Build its upper half in logical pixels.
    for (int band = 2; band <= 60; band += 2) {
      const auto radius = static_cast<float>(60 - band);
      const auto half = std::sqrt(3'600.0F - radius * radius);
      const auto color = 0xff0000ffU | (static_cast<std::uint32_t>(237 - band) << 8) | 0x360000U;
      scene.draws.push_back({{}, {0, 0, 1, 1}, {center - half, static_cast<float>(100 + band)},
                             {}, {half * 2, 2}, 0, color});
    }
    for (int layer = 0; layer < 3; ++layer) {
      for (int index = 0; index < 11; ++index) {
        auto house = art_.houses[static_cast<std::size_t>(layer == 0 ? 1 : 0)];
        const auto drift = std::fmod(steps * 0.05F * static_cast<float>(layer + 1), 48.0F);
        house.position = {static_cast<float>(index * 48) - drift, 163.0F + static_cast<float>(layer)};
        house.color = layer == 0 ? 0xff292336 : layer == 1 ? 0xff161024 : 0xff070712;
        scene.draws.push_back(std::move(house));
      }
    }
    shade(0, 40, 0xffffffff, 0xffffffff);
    shade(230, 270, 0xffffffff, 0xffffffff);
    label("fntDetails", "LEVEL  THE METRO", {13, 6}, 1, 0, white);
    label("fntDetails", "TIME  " + std::to_string(summary.elapsedSteps / 60) + "s",
          {13, 22}, 1, 0, white);
    label("fntDetails", "HIGH SCORE  " + std::to_string(progress_.highScore), {width - 13, 6}, 1, 1, yellow);
    label("fntDetails", "SCORE  " + std::to_string(summary.total()), {width - 13, 22}, 1, 1, yellow);
    const auto revealed = shownFeats();
    for (std::size_t index = 0; index < std::min<std::size_t>(revealed, 13); ++index) {
      label("fntFeats", summary.feats[revealed - 1 - index], {width - 55, 44 + 11 * static_cast<float>(index)},
            0.70F, 1, mint);
    }
    if (revealed < summary.feats.size()) {
      const auto pulse = std::sin(static_cast<float>(pageTicks_ % featRevealSteps) * 0.28F);
      label("fntChapter", summary.feats[revealed], {center, 181}, 0.5F + pulse * 0.09F, 0.5F, yellow);
    } else {
      const auto slide = static_cast<float>(pageTicks_ - static_cast<int>(summary.feats.size()) * featRevealSteps);
      label("fntGrading", "GRADE", {std::min(305.0F, 10 + 8 * slide), 186}, 0.8F, 0.5F, yellow);
      if (canContinue()) {
        label("fntGrade", summary.grade(), {410, 166}, 0.87F, 0.5F, 0xffaaaaff);
        points("PLAY STYLE", {55, 183}, 0.65F, 0, white);
        points(summary.playStyle(), {55, 200}, 0.75F, 0, mint);
      }
    }
    prompt = canContinue() ? "LMB CONTINUE" : "";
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
