#pragma once

#include "scene/Sound.hpp"

#include <types/types.h>

#include <array>
#include <filesystem>
#include <vector>

namespace openhotline {

struct SoundSource {
  Sound sound;
  std::filesystem::path file;
  // Linear gain from the GMX sound resource.
  f32 volume;
  // In seconds. The game stops some recordings early, and zero plays the whole one.
  f32 length = 0;
};

// Reads the recordings of every Sound. A sound with several recordings has one entry for each.
std::vector<SoundSource> loadGmxSounds(const std::filesystem::path& rooms);

// One file for each Music.
using MusicFiles = std::array<std::filesystem::path, static_cast<usize>(Music::Count)>;
MusicFiles findGmxMusic(const std::filesystem::path& rooms);

}
