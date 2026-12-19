#include "ChapterScreen.hpp"

#include "Film.hpp"
#include "Mask.hpp"
#include "Palette.hpp"

#include <glm/common.hpp>

#include <fmt/format.h>

#include <string_view>

namespace openhotline {
namespace {

using namespace gm;

struct ChapterName {
  std::string_view number;
  std::string_view title;
};

constexpr std::array<ChapterName, chapterCount> chapters{{
    {"PRELUDE", "THE METRO"}, {"CHAPTER ONE", "NO TALK"}, {"CHAPTER TWO", "OVERDOSE"}, {"CHAPTER THREE", "DECADENCE"},
    {"CHAPTER FOUR", "TENSION"}, {"CHAPTER FIVE", "FULL HOUSE"}, {"CHAPTER SIX", "CLEAN HIT"}, {"CHAPTER SEVEN", "NEIGHBORS"},
    {"CHAPTER EIGHT", "PUSH IT"}, {"CHAPTER NINE", "CRACKDOWN"}, {"CHAPTER TEN", "HOT&HEAVY"}, {"CHAPTER ELEVEN", "DEADLINE"},
    {"CHAPTER TWELVE", "TRAUMA"}, {"CHAPTER THIRTEEN", "ASSAULT"}, {"CHAPTER FOURTEEN", "VENGEANCE"}, {"FINAL CHAPTER", "SHOWDOWN"}}};

// Two buildings have more floors and start complete.
f32 startLayers(usize chapter) { return chapter == 0 || chapter == 8 ? 16 : 8; }

}

ChapterScreen::ChapterScreen(GameProgress progress) : progress_(progress) {}

std::optional<ChapterScreen::Choice> ChapterScreen::step(const MenuInput& input) {
  ++steps_;
  palms_.step();
  mapAngle_ += 0.5F;
  slide_ = details_ ? std::max(-96.0F, slide_ - 8) : std::min(0.0F, slide_ + 8);
  layers_ += std::clamp(shownLayers_ - layers_, -0.25F, 0.25F);

  const auto vertical = vertical_.step(input.direction.y);
  if (vertical != 0) shownLayers_ = std::clamp(shownLayers_ - static_cast<f32>(vertical) * 8, 8.0F, 16.0F);
  const auto sideways = sideways_.step(input.direction.x);
  if (sideways != 0 && details_) intro_ = !intro_;
  if (sideways != 0 && !details_) {
    chapter_ = (chapter_ + chapterCount + static_cast<usize>(sideways)) % chapterCount;
    mapAngle_ = 180;
    shownLayers_ = startLayers(chapter_);
    layers_ = 0;
  }

  if (input.back) {
    if (!details_) return Choice::Back;
    details_ = false;
  } else if (input.confirm) {
    if (details_ && !locked()) return Choice::Play;
    details_ = true;
  }
  return std::nullopt;
}

void ChapterScreen::append(std::vector<SpriteDraw>& draws, const ChapterArt& art, glm::vec2 view, f32 amount) const {
  const auto dir = 90 + (static_cast<f32>(steps_) + amount - 1) * 0.25F;
  const auto middle = view * 0.5F;
  const auto top = glm::mix(black, glm::mix(glm::mix(lime, yellow, 0.5F + 0.5F * cosine(dir * 3.12F)), maroon, 0.125F - 0.125F * sine(dir * 1.73F)),
                            0.35F - 0.25F * sine(dir * 1.73F));
  const auto bottom = glm::mix(black, glm::mix(aqua, fuchsia, 0.5F + 0.5F * cosine(dir * 3.12F)), 0.5F + 0.25F * cosine(dir * 1.13F));
  draws.push_back(filledRectangle({0, 44}, {view.x, view.y - 43}, pack(top), Gradient{pack(bottom), false}));
  const auto glow = glm::mix(glm::mix(glm::mix(blue, red, 0.5F + 0.5F * cosine(dir * 3.12F)), yellow, 0.125F - 0.125F * sine(dir * 1.73F)),
                             glm::mix(white, fuchsia, 0.5F + 0.3F * cosine(dir)), 0.5F + 0.5F * cosine(dir * 2.33F));
  palms_.append(draws, art.palms, middle, 250, glow, amount);

  // GMX tints the surface with all of these as a whole.
  const auto light = glm::mix(white, glm::mix(aqua, fuchsia, 0.5F + 0.5F * cosine(dir * 3)), 0.25F + 0.25F * cosine(dir));
  const auto lit = [&](glm::vec3 color) { return pack(color * light); };
  std::vector<SpriteDraw> sprites;

  const auto& map = art.maps[chapter_];
  const auto roof = glm::mix(aqua, fuchsia, 0.5F + 0.5F * cosine(dir * 3.12F));
  for (usize layer = 0; layer < std::min(map.size(), static_cast<usize>(layers_)); ++layer) {
    const auto level = static_cast<f32>(layer);
    const auto share = level / static_cast<f32>(map.size());
    auto pose = map[layer];
    pose.position = {middle.x + slide_ * 0.75F, view.y * 0.53F - level * 0.6F};
    pose.scale = glm::vec2(1 + level * 0.01F);
    pose.rotation = mapAngle_ + (amount - 1) * 0.5F;
    pose.color = lit(locked() ? glm::mix(darkGray, black, share) : glm::mix(roof, white, share));
    sprites.push_back(std::move(pose));
  }

  // The details come in from the right with the same movement.
  const glm::vec2 column{middle.x + 5 + (96 + slide_) * 3.3F, 104};
  if (slide_ < 0) {
    const auto line = [&](const Font& font, std::string_view text, glm::vec2 offset, glm::vec3 color) {
      appendText(sprites, font, text, {.anchor = column + offset}, lit(color));
    };
    const auto record = chapter_ < playableChapters ? progress_.chapters[chapter_] : ChapterRecord{};
    const bool played = !locked() && record.highScore > 0;
    line(art.date, "HIGHSCORE:", {0, 0}, yellow);
    line(art.date, played ? fmt::format("{}", record.highScore) : "-", {textWidth(art.date, "HIGHSCORE: "), 0}, white);
    line(art.date, "GRADE:", {0, 15}, lime);
    line(art.date, "START WITH INTRO:", {0, 44}, yellow);
    line(art.date, "YES", {0, 54}, intro_ ? white : gray);
    line(art.date, "/", {textWidth(art.date, "YES"), 54}, gray);
    line(art.date, "NO", {textWidth(art.date, "YES/"), 54}, intro_ ? gray : white);
    line(art.grade, played ? MissionResults::gradeName(record.bestGrade) : "-", {46, 3}, red);
  }

  const auto stack = [&](std::string_view text, f32 y, f32 direction, f32 pulse, glm::vec3 color) {
    const auto count = std::lround(std::clamp(7 + 15 * cosine(pulse), 1.0F, 22.0F));
    for (i32 layer = 0; layer < count; ++layer) {
      const auto level = static_cast<f32>(layer);
      appendText(sprites, art.menu, text, {.anchor = {middle.x, y + direction * level * 0.5F}, .alignment = {0.5F, 0.5F},
                                           .scale = glm::vec2(1 + level * 0.01F)}, lit(glm::mix(color, white, level / 22)));
    }
  };
  const auto blend = 0.5F + 0.5F * cosine(dir * 3.232F);
  stack(chapters[chapter_].number, view.y * 0.28F, -1, dir * 15, glm::mix(lime, yellow, blend));
  stack(locked() ? "LOCKED" : chapters[chapter_].title, view.y * 0.72F, 1, dir * 15 - 180, glm::mix(aqua, fuchsia, blend));
  appendOutlined(draws, std::move(sprites));

  if (slide_ < 0) {
    // The mask and the letter of the chapter stay black until the player has them.
    const auto find = [&](SpriteDraw pose, glm::vec2 offset, f32 angle, bool found) {
      pose.position = column + offset;
      pose.rotation = angle;
      pose.color = pack(found ? white : black);
      draws.push_back(std::move(pose));
    };
    find(art.masks.at(chapter_ + 1), {6.5F, 32}, -90, !locked() && progress_.masks.test(chapter_ + 1));
    find(art.letter, {17.5F, 32}, 0, !locked() && progress_.letters.test(chapterInfo(static_cast<Chapter>(chapter_)).letter));
  }
  appendBars(draws, view, 44);
}

}
