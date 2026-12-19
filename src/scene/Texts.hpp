#pragma once

#include "text_generated.h"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace openhotline {

// The words of the game in the current language, from resources/text/. Views of them stay valid until the end.
const textdata::TextsT& texts();

// Switches to a language, such as "en". The root is the directory above the rooms. Call this from the main thread.
void loadTexts(const std::filesystem::path& root, std::string_view language);
// The code of the current language.
std::string_view language();
// The codes of all languages in the app bundle, in alphabetical order.
std::span<const std::string> languages();
// The code of the first language on the list that the app has. The names can have a region, such as "ru-RU".
std::string_view supportedLanguage(std::span<const std::string> preferred);

}
