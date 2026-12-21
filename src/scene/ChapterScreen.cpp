#include "ChapterScreen.hpp"
#include "Film.hpp"
#include "Mask.hpp"
#include "Palette.hpp"
#include "Texts.hpp"
#include <glm/common.hpp>
#include <fmt/format.h>
#include <string_view>
#include <utility>

namespace oh {
namespace {

using namespace gm;

// Two buildings have more floors and start complete.
f32 startLayers(usize chapter) { return chapter == 0 || chapter == 8 ? 16 : 8; }

// A finger that lets the row of chapters go at this speed, in GMX pixels a step, sends it on to the next chapter in its
// direction. A slower one leaves it with the nearest chapter.
constexpr f32 flickSpeed = 3;
// The row keeps no more than this speed of the finger, in pages a step.
constexpr f32 fastestRow = 0.15F;
// The row comes to rest like a weight on a spring that is damped so much that it just does not swing past the chapter:
// each step the speed loses this share of itself and this share of the way that is left. Half a page takes a third of a
// second.
constexpr f32 rowDamping = 0.6F;
constexpr f32 rowStiffness = 0.135F;
// The row stands still when less than a quarter of a pixel is left, in pages.
constexpr f32 rowRest = 0.0005F;

// The details of the chapter stand in a column from here, relative to the middle of the view, once they are open. The
// question about the story is on this line of it, and the answer below.
constexpr glm::vec2 detailsColumn{5, -31};
constexpr f32 introLine = 44;
constexpr f32 answerLine = 54;

// A click on the two lines about the story, with some room around them for a finger. The translations are of different
// lengths, so the lines reach to the edge of the view.
bool onIntroLines(glm::vec2 click) {
  const auto place = click - detailsColumn;
  return place.x >= -8 && place.y >= introLine - 6 && place.y <= answerLine + 16;
}

}

ChapterScreen::ChapterScreen(GameProgress progress) : progress_(progress) {}

usize ChapterScreen::beside(i32 side) const {
  const auto count = static_cast<i32>(chapterCount);
  return static_cast<usize>((static_cast<i32>(chapter_) + side % count + count) % count);
}

void ChapterScreen::showBeside(i32 side) {
  if (side == besideSide_) return;
  besideSide_ = side;
  if (side == 0) return;
  const auto layers = startLayers(beside(side));
  beside_ = {layers, layers};
}

void ChapterScreen::cross(i32 side) {
  showBeside(side);
  chapter_ = beside(side);
  std::swap(building_, beside_);
  besideSide_ = -side;
  offset_ -= static_cast<f32>(side);
  previousOffset_ -= static_cast<f32>(side);
}

void ChapterScreen::scroll(const MenuInput& input) {
  previousOffset_ = offset_;
  const auto page = std::max(1.0F, input.view.x);
  // The details stay on their chapter.
  if (input.drag && !details_) {
    // The row follows the finger exactly: one that drags to the left pulls the next chapter in from the right.
    const auto moved = (dragged_.value_or(input.drag->x) - input.drag->x) / page;
    if (!dragged_) speed_ = 0;
    dragged_ = input.drag->x;
    offset_ += moved;
    // The last movements of a finger are uneven, so the speed is a mean that forgets quickly.
    speed_ = glm::mix(speed_, moved, 0.5F);
    // Under a finger the chapter that is nearer to the middle is the chosen one.
    while (std::abs(offset_) > 0.5F) cross(offset_ > 0 ? 1 : -1);
  } else {
    if (dragged_) {
      dragged_.reset();
      speed_ = std::clamp(speed_, -fastestRow, fastestRow);
      // A quick finger turns the page that it has begun to pull in. One that flicks back keeps the chapter.
      if (std::abs(speed_) * page >= flickSpeed && speed_ * offset_ > 0) cross(speed_ > 0 ? 1 : -1);
    }
    speed_ -= rowStiffness * offset_ + rowDamping * speed_;
    offset_ += speed_;
    if (std::abs(offset_) < rowRest && std::abs(speed_) < rowRest) offset_ = speed_ = 0;
  }
  showBeside(offset_ > 0 ? 1 : offset_ < 0 ? -1 : 0);
}

std::optional<ChapterScreen::Choice> ChapterScreen::step(const MenuInput& input) {
  ++steps_;
  palms_.step();
  mapAngle_ += 0.5F;
  slide_ = details_ ? std::max(-96.0F, slide_ - 8) : std::min(0.0F, slide_ + 8);
  for (auto* building : {&building_, &beside_}) building->layers += std::clamp(building->shown - building->layers, -0.25F, 0.25F);

  const auto vertical = vertical_.step(input.direction.y);
  if (vertical != 0) building_.shown = std::clamp(building_.shown - static_cast<f32>(vertical) * 8, 8.0F, 16.0F);
  const auto sideways = sideways_.step(input.direction.x);
  if (sideways != 0 && details_) intro_ = !intro_;
  if (sideways != 0 && !details_) {
    // A key turns the page at once, as in GMX, also under a finger.
    chapter_ = beside(sideways);
    mapAngle_ = 180;
    building_ = {0, startLayers(chapter_)};
    offset_ = speed_ = 0;
    besideSide_ = 0;
  }
  scroll(input);

  if (input.back) {
    if (!details_) return Choice::Back;
    details_ = false;
  } else if (details_ && input.click && onIntroLines(*input.click)) {
    intro_ = !intro_;
  } else if (input.confirm || input.click) {
    // A finger drags the row of chapters, so a tap anywhere confirms. The bonus chapters have no score, no finds and no
    // story, so they start at once.
    const bool bonus = chapterInfo(static_cast<Chapter>(chapter_)).bonus;
    if ((details_ || bonus) && !locked()) return Choice::Play;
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

  // The chosen chapter, and the one beside it while the row stands between the two. A page is as wide as the view, so a
  // chapter at rest has the view to itself.
  struct Page {
    usize chapter;
    // Its middle from that of the view.
    f32 shift;
    f32 layers;
  };
  std::vector<Page> pages;
  const auto offset = glm::mix(previousOffset_, offset_, amount);
  for (const i32 side : {-1, 0, 1}) {
    const auto place = static_cast<f32>(side) - offset;
    if (std::abs(place) >= 1) continue;
    const auto chapter = beside(side);
    pages.push_back({chapter, place * view.x, side == 0 ? building_.layers : side == besideSide_ ? beside_.layers : startLayers(chapter)});
  }

  const auto roof = glm::mix(aqua, fuchsia, 0.5F + 0.5F * cosine(dir * 3.12F));
  for (const auto& page : pages) {
    const auto& map = art.maps[page.chapter];
    for (usize layer = 0; layer < std::min(map.size(), static_cast<usize>(page.layers)); ++layer) {
      const auto level = static_cast<f32>(layer);
      const auto share = level / static_cast<f32>(map.size());
      auto pose = map[layer];
      pose.position = {middle.x + slide_ * 0.75F + page.shift, view.y * 0.53F - level * 0.6F};
      pose.scale = glm::vec2(1 + level * 0.01F);
      pose.rotation = mapAngle_ + (amount - 1) * 0.5F;
      pose.color = lit(locked(page.chapter) ? glm::mix(darkGray, black, share) : glm::mix(roof, white, share));
      sprites.push_back(std::move(pose));
    }
  }

  // The details come in from the right with the same movement.
  const auto column = middle + detailsColumn + glm::vec2((96 + slide_) * 3.3F, 0);
  const auto& words = *texts().levels;
  if (slide_ < 0) {
    const auto line = [&](const Font& font, std::string_view text, glm::vec2 offset, glm::vec3 color) {
      appendText(sprites, font, text, {.anchor = column + offset}, lit(color));
    };
    const auto record = chapter_ < playableChapters ? progress_.chapters[chapter_] : ChapterRecord{};
    const bool played = !locked() && record.highScore > 0;
    line(art.date, words.high_score, {0, 0}, yellow);
    line(art.date, played ? fmt::format("{}", record.highScore) : "-", {textWidth(art.date, words.high_score) + textWidth(art.date, " "), 0}, white);
    line(art.date, words.grade, {0, 15}, lime);
    line(art.date, words.start_with_intro, {0, introLine}, yellow);
    line(art.date, words.yes, {0, answerLine}, intro_ ? white : gray);
    line(art.date, "/", {textWidth(art.date, words.yes), answerLine}, gray);
    line(art.date, words.no, {textWidth(art.date, words.yes) + textWidth(art.date, "/"), answerLine}, intro_ ? gray : white);
    line(art.grade, played ? MissionResults::gradeName(record.bestGrade) : "-", {std::max(46.0F, textWidth(art.date, words.grade) + 4), 3}, red);
  }

  const auto stack = [&](std::string_view text, glm::vec2 place, f32 direction, f32 pulse, glm::vec3 color) {
    const auto count = std::lround(std::clamp(7 + 15 * cosine(pulse), 1.0F, 22.0F));
    for (i32 layer = 0; layer < count; ++layer) {
      const auto level = static_cast<f32>(layer);
      appendText(sprites, art.menu, text, {.anchor = {place.x, place.y + direction * level * 0.5F}, .alignment = {0.5F, 0.5F},
                                           .scale = glm::vec2(1 + level * 0.01F)}, lit(glm::mix(color, white, level / 22)));
    }
  };
  const auto blend = 0.5F + 0.5F * cosine(dir * 3.232F);
  for (const auto& page : pages) {
    const auto& chapter = *texts().chapters[page.chapter];
    const auto x = middle.x + page.shift;
    stack(chapter.number, {x, view.y * 0.28F}, -1, dir * 15, glm::mix(lime, yellow, blend));
    stack(locked(page.chapter) ? words.locked : chapter.title, {x, view.y * 0.72F}, 1, dir * 15 - 180, glm::mix(aqua, fuchsia, blend));
  }
  appendOutlined(draws, std::move(sprites));

  if (slide_ < 0) {
    // The mask and the letter of the chapter stay black until the player has them. Two chapters have no mask, and the biker finds no letter.
    const auto& info = chapterInfo(static_cast<Chapter>(chapter_));
    const auto find = [&](SpriteDraw pose, glm::vec2 offset, f32 angle, bool found) {
      pose.position = column + offset;
      pose.rotation = angle;
      pose.color = pack(found ? white : black);
      draws.push_back(std::move(pose));
    };
    if (info.mask == noMask) find(art.noMask, {6.5F, 32}, 0, true);
    else find(art.masks.at(static_cast<usize>(info.mask)), {6.5F, 32}, -90, !locked() && progress_.masks.test(static_cast<usize>(info.mask)));
    if (info.letter) find(art.letter, {17.5F, 32}, 0, !locked() && progress_.letters.test(*info.letter));
  }
  appendBars(draws, view, 44);
}

}
