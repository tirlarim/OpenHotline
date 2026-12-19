#pragma once

#include "scene/Text.hpp"

#include <filesystem>
#include <string_view>

namespace openhotline::gmx {

Font loadFont(const std::filesystem::path& root, std::string_view name);

}
