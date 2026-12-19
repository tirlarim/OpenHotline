#include "TestSupport.hpp"

#include "gmx/Catalog.hpp"

#include <fstream>

namespace openhotline::test {
namespace {

std::string readFile(const std::filesystem::path& path) {
  std::ifstream stream(path);
  return {std::istreambuf_iterator<char>(stream), {}};
}

TEST_F(MetroTest, TextsNeedAKnownLanguage) {
  EXPECT_THROW(loadTexts(rooms.parent_path(), "nowhere"), RuntimeError);
  EXPECT_FALSE(texts().menu->start_game.empty()) << "The old language stays";
}

TEST_F(MetroTest, PlayableChaptersHaveAllTheirWords) {
  for (usize index = 0; index < playableChapters; ++index) {
    const auto& words = chapterText(static_cast<Chapter>(index));
    EXPECT_FALSE(words.opening.empty()) << words.title;
    EXPECT_FALSE(words.street.empty()) << words.title;
    EXPECT_FALSE(words.date.empty()) << words.title;
  }
}

TEST_F(MetroTest, FontsHaveEveryLetterOfTheTexts) {
  std::set<i32> letters;
  const auto json = readFile(std::filesystem::path(OPENHOTLINE_TEST_RESOURCES) / "text/en.json");
  for (std::string_view rest = json; !rest.empty();) letters.insert(takeLetter(rest));
  // Line breaks are no letters, and only the title of the window has dashes.
  letters.erase('\n');
  letters.erase(0x2014);
  for (const auto* name : {"fntBands", "fntChapter", "fntCheckpoint", "fntDate", "fntDescription", "fntDetails", "fntFeats", "fntGrading",
                           "fntMenu", "fntPart", "fntPointShow", "fntScore", "fntScoreUpdate", "fntUnlock"}) {
    const auto font = gmx::loadFont(rooms.parent_path(), name);
    for (const auto letter : letters) EXPECT_TRUE(font.glyphs.contains(letter)) << name << " has no U+" << std::hex << letter;
    if (name == std::string_view("fntBands")) continue;
    ASSERT_TRUE(font.fallback) << name;
    EXPECT_TRUE(font.fallback->glyphs.contains(0x416)) << name << " has no Cyrillic letters";
    EXPECT_EQ(lineHeight(*font.fallback), lineHeight(font)) << name;
  }
}

}
}
