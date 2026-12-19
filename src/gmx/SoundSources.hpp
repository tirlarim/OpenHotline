#pragma once

#include "scene/Sound.hpp"

#include <types/types.h>

#include <filesystem>
#include <vector>

namespace openhotline {

struct SoundSource {
  Sound sound;
  std::filesystem::path file;
  // Linear gain from the GMX sound resource.
  f32 volume;
};

// Reads the recordings of every Sound. A sound with several recordings has one entry for each.
std::vector<SoundSource> loadGmxSounds(const std::filesystem::path& rooms);

}
