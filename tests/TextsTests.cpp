#include "TestSupport.hpp"
#include "gmx/Catalog.hpp"
#include "scene/FrontEnd.hpp"
#include <fstream>

namespace oh::test {
namespace {

std::string readFile(const std::filesystem::path& path) {
  std::ifstream stream(path);
  return {std::istreambuf_iterator<char>(stream), {}};
}

TEST_F(GameTest, TextsNeedAKnownLanguage) {
  EXPECT_THROW(loadTexts(rooms.parent_path(), "nowhere"), RuntimeError);
  EXPECT_FALSE(texts().menu->start_game.empty()) << "The old language stays";
}

TEST_F(GameTest, LanguageFollowsTheSystem) {
  EXPECT_EQ(language(), "en");
  EXPECT_TRUE(std::ranges::contains(languages(), "en"));
  EXPECT_TRUE(std::ranges::is_sorted(languages()));
  const auto chosen = [](std::vector<std::string> preferred) { return std::string(supportedLanguage(preferred)); };
  EXPECT_EQ(chosen({"ru-RU", "en-US"}), "ru");
  EXPECT_EQ(chosen({"uk-UA", "ru-UA"}), "ru") << "The first one that the game has";
  EXPECT_EQ(chosen({"en-GB", "ru"}), "en");
  EXPECT_EQ(chosen({"ja-JP"}), "ja");
  EXPECT_EQ(chosen({"pt-PT"}), "pt") << "Brazilian Portuguese stands for all of them";
  EXPECT_EQ(chosen({"zh-Hans"}), "en");
  EXPECT_EQ(chosen({}), "en");
}

class LanguageTest : public GameTest {
protected:
  void TearDown() override {
    if (!IsSkipped()) loadTexts(rooms.parent_path(), "en");
  }

  // The files of all languages by their code.
  std::map<std::string, std::filesystem::path> files() const {
    std::map<std::string, std::filesystem::path> result;
    for (const auto& file : std::filesystem::directory_iterator(std::filesystem::path(OPENHOTLINE_TEST_RESOURCES) / "text")) {
      if (file.path().extension() == ".json") result.emplace(file.path().stem().string(), file.path());
    }
    return result;
  }
};

TEST_F(LanguageTest, PlayableChaptersHaveAllTheirWords) {
  for (const auto& [language, file] : files()) {
    loadTexts(rooms.parent_path(), language);
    for (usize index = 0; index < playableChapters; ++index) {
      const auto& words = chapterText(static_cast<Chapter>(index));
      EXPECT_FALSE(words.opening.empty()) << language << " " << words.title;
      // The story does not tell where and when the end of the first player happens, and the bonus chapters have no story.
      const auto chapter = static_cast<Chapter>(index);
      if (chapter == Chapter::Showdown || chapterInfo(chapter).bonus) continue;
      // Nobody tells the player the address of the hospital.
      EXPECT_EQ(words.street.empty(), chapter == Chapter::Trauma) << language << " " << words.title;
      EXPECT_FALSE(words.date.empty()) << language << " " << words.title;
    }
  }
}

TEST_F(LanguageTest, EverySpeechFitsIntoTheView) {
  const auto font = gmx::loadFont(rooms.parent_path(), "fntScore");
  for (const auto& [language, file] : files()) {
    loadTexts(rooms.parent_path(), language);
    const auto& all = *texts().speeches;
    for (const auto* speech : {&all.tutorial_welcome, &all.tutorial_bat, &all.tutorial_gun, &all.tutorial_farewell, &all.tutorial_welcome_gamepad,
                               &all.tutorial_bat_gamepad, &all.tutorial_gun_gamepad, &all.tutorial_farewell_gamepad, &all.dream_horse_greets,
                               &all.dream_rooster_knows, &all.dream_owl_rejects, &all.dream_horse_warns, &all.dream_rooster_hints, &all.phone_bakery,
                               &all.phone_babysitter, &all.phone_clinic, &all.letter_order, &all.newsletter, &all.cutting_six_bodies,
                               &all.cutting_monster, &all.store_clerk, &all.pizza_clerk, &all.video_clerk, &all.alley_hobo, &all.phone_date,
                               &all.cutting_massacre, &all.barkeeper, &all.producer_greets, &all.producer_pleads, &all.girl_gives_up,
                               &all.girl_left_behind, &all.dream_horse_worries, &all.dream_owl_leaves, &all.dream_rooster_refuses,
                               &all.dream_horse_advises, &all.dream_rooster_predicts, &all.phone_club, &all.clerk_warns, &all.biker_gurgles,
                               &all.clerk_denies, &all.clerk_forgets, &all.phone_open_house, &all.cook_killer, &all.dog_owner, &all.dead_dog,
                               &all.phone_sauna, &all.familiar_stranger, &all.phone_office, &all.kitchen_corpse, &all.bar_stranger,
                               &all.dead_drinker, &all.driver_gives_up, &all.murderer_waits, &all.dead_girl, &all.dream_player_leaves,
                               &all.police_asks, &all.doctor_answers, &all.police_insists, &all.doctor_sighs, &all.police_complains,
                               &all.doctor_doubts, &all.doctor_stops_patient, &all.police_stops_patient, &all.police_files, &all.club_owner_denies, &all.club_owner_pleads, &all.chief_orders, &all.prisoner_excuses, &all.prisoner_beaten,
                               &all.prisoner_shot, &all.boss_greets, &all.bodyguard_steps_in, &all.boss_is_impressed,
                               &all.boss_gives_up, &all.phone_sleepless, &all.old_man, &all.biker_wants_out, &all.bar_keeper_talks,
                               &all.biker_asks, &all.hideout_man_talks, &all.phone_parcel, &all.brandon_chants, &all.wiley_asks, &all.brandon_scolds, &all.phone_jane, &all.executive_pleads,
                               &all.biker_finds_address, &all.biker_warns, &all.biker_mocks,
                               &all.phone_tombstone, &all.computer_locked, &all.computer_opens,
                               &all.answer_down_here, &all.answer_who_are_you, &all.answer_working_for, &all.answer_phone_guys, &all.answer_a_game,
                               &all.answer_why_do_this, &all.answer_why_kill, &all.answer_pointless, &all.answer_thats_it, &all.answer_last_words,
                               &all.janitors_confess, &std::as_const(texts().interrogation->questions),
                               &std::as_const(texts().french->alley_hobo), &std::as_const(texts().french->producer_greets), &std::as_const(texts().french->producer_pleads),
                               &std::as_const(texts().french->girl_gives_up), &std::as_const(texts().french->girl_left_behind), &std::as_const(texts().french->phone_change_of_plans),
                               &std::as_const(texts().french->biker_threatens), &std::as_const(texts().french->biker_despairs), &std::as_const(texts().french->driver_gives_up),
                               &std::as_const(texts().french->chief_orders), &std::as_const(texts().french->prisoner_excuses), &std::as_const(texts().french->prisoner_beaten),
                               &std::as_const(texts().french->prisoner_shot), &std::as_const(texts().french->club_owner_denies), &std::as_const(texts().french->club_owner_pleads),
                               &std::as_const(texts().french->boss_greets), &std::as_const(texts().french->bodyguard_steps_in), &std::as_const(texts().french->boss_is_impressed),
                               &std::as_const(texts().french->boss_gives_up), &std::as_const(texts().french->phone_sleepless), &std::as_const(texts().french->old_man), &std::as_const(texts().french->wiley_asks)}) {
      ASSERT_FALSE(speech->empty());
      for (const auto& page : *speech) {
        EXPECT_LE(std::ranges::count(page, '\n'), 1) << language << ": " << page;
        for (const auto pad : {std::optional<PadBrand>(), std::optional(PadBrand::Xbox), std::optional(PadBrand::PlayStation), std::optional(PadBrand::Nintendo)}) {
          for (const auto line : std::views::split(upperCase(withKeys(page, {}, pad)), '\n')) {
            // The text begins 17 pixels from the left edge, and the view is 480 pixels wide.
            EXPECT_LE(textWidth(font, std::string_view(line)), 480 - 2 * 17) << language << ": " << page;
          }
        }
      }
    }
  }
}

TEST_F(LanguageTest, TutorialForAGamepadNamesOnlyItsButtons) {
  for (const auto& [language, file] : files()) {
    loadTexts(rooms.parent_path(), language);
    const auto& all = *texts().speeches;
    // The keyboard and the words for a mouse in the eight languages.
    constexpr std::array keys{"{move}", "MOUSE", "MAUS", "RATÓN", "SOURIS", "CLIC", "МЫШ", "КЛАВИШ", "MYSZ", "マウス"};
    for (const auto& [plain, gamepad] : {std::pair(&all.tutorial_welcome, &all.tutorial_welcome_gamepad), std::pair(&all.tutorial_bat, &all.tutorial_bat_gamepad),
                                         std::pair(&all.tutorial_gun, &all.tutorial_gun_gamepad), std::pair(&all.tutorial_farewell, &all.tutorial_farewell_gamepad)}) {
      ASSERT_EQ(plain->size(), gamepad->size()) << language << ": the pages change places while the player reads";
      for (const auto& page : *gamepad) {
        for (const std::string_view key : keys) EXPECT_FALSE((page + upperCase(page)).contains(key)) << language << ": " << page;
        EXPECT_FALSE(withKeys(page, {}, PadBrand::Xbox).contains('{')) << language << ": " << page;
      }
    }
  }
}

TEST_F(LanguageTest, LinesWithAChoiceFitIntoTheTitle) {
  for (const auto& [language, file] : files()) {
    loadTexts(rooms.parent_path(), language);
    const auto font = loadFrontEndArt(rooms).title.menu;
    const auto& words = *texts().menu;
    for (const auto& line : {words.background_sound, words.less_talk}) {
      for (const auto& state : {words.on, words.off}) {
        EXPECT_LE(textWidth(font, withValue(line, "state", state)), 480 - 2 * 17) << language << ": " << line;
      }
    }
    for (const auto& mode : {words.on_release, words.on_touch, words.at_the_rim}) {
      EXPECT_LE(textWidth(font, withValue(words.gun_fires, "mode", mode)), 480 - 2 * 17) << language << ": " << mode;
    }
  }
}

TEST_F(LanguageTest, TranslationsKeepTheValues) {
  // All names in braces with their number, such as {points}.
  const auto values = [](const std::string& text) {
    std::map<std::string, i32> result;
    for (auto at = text.find('{'); at != text.npos; at = text.find('{', at + 1)) {
      const auto end = text.find_first_not_of("abcdefghijklmnopqrstuvwxyz", at + 1);
      if (end != at + 1 && end != text.npos && text[end] == '}') ++result[text.substr(at + 1, end - at - 1)];
    }
    return result;
  };
  const auto all = files();
  const auto english = values(readFile(all.at("en")));
  EXPECT_TRUE(english.contains("points"));
  for (const auto& [language, file] : all) EXPECT_EQ(values(readFile(file)), english) << language;
}

TEST_F(LanguageTest, FontsHaveEveryLetterOfTheTexts) {
  std::set<i32> letters;
  for (const auto& [language, file] : files()) {
    const auto json = readFile(file);
    for (std::string_view rest = json; !rest.empty();) letters.insert(takeLetter(rest));
  }
  // Line breaks are no letters, and only the title of the window has long dashes.
  letters.erase('\n');
  letters.erase(0x2014);
  EXPECT_TRUE(letters.contains(0x416)) << "There is a Russian text";
  EXPECT_TRUE(letters.contains(0x65E5)) << "There is a Japanese text";
  // The musicians keep their names in every language, so fntBands is not here.
  for (const auto* name : {"fntChapter", "fntCheckpoint", "fntCredits", "fntDate", "fntDescription", "fntDetails", "fntFeats", "fntGrading",
                           "fntMenu", "fntPart", "fntPointShow", "fntScore", "fntScoreUpdate", "fntUnlock"}) {
    const auto font = gmx::loadFont(rooms.parent_path(), name);
    ASSERT_TRUE(font.fallback) << name;
    for (const auto* other = font.fallback.get(); other; other = other->fallback.get()) EXPECT_EQ(lineHeight(*other), lineHeight(font)) << name;
    const auto has = [&](i32 letter) {
      for (const auto* other = &font; other; other = other->fallback.get()) {
        if (other->glyphs.contains(letter)) return true;
      }
      return false;
    };
    for (const auto letter : letters) EXPECT_TRUE(has(letter)) << name << " has no U+" << std::hex << letter;
  }
}

}
}
