#pragma once

#include <filesystem>

namespace openhotline {

int runMacApp(bool checkWindow, const std::filesystem::path& capture = {});

}
