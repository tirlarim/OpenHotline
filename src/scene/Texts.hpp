#pragma once

#include "text_generated.h"

#include <filesystem>
#include <string_view>

namespace openhotline {

// The words of the game in the current language, from resources/text/. Views of them stay valid until the end.
const textdata::TextsT& texts();

// Switches to a language, such as "en". The root is the directory above the rooms. Call this from the main thread.
void loadTexts(const std::filesystem::path& root, std::string_view language);

}
