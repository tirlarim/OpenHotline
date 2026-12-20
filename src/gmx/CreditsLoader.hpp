#pragma once
#include "credits_generated.h"
#include <filesystem>

namespace oh::gmx {

// The names of the authors, from resources/credits.json. The root is the directory above the rooms.
creditsdata::CreditsT loadCredits(const std::filesystem::path& root);

}
