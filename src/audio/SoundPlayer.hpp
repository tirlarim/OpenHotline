#pragma once

#include "gmx/SoundSources.hpp"
#include "scene/Sound.hpp"

#include <types/types.h>

#include <memory>
#include <span>
#include <vector>

namespace openhotline {

// Mixes short recordings on the default output device. Sounds overlap, as in GMX.
class SoundPlayer {
public:
  // Without an output device the player stays silent, so the game still runs.
  explicit SoundPlayer(const std::vector<SoundSource>& sources);
  ~SoundPlayer();
  SoundPlayer(const SoundPlayer&) = delete;
  SoundPlayer& operator=(const SoundPlayer&) = delete;

  void play(std::span<const Sound> sounds);

private:
  struct Device;
  std::unique_ptr<Device> device_;
};

}
