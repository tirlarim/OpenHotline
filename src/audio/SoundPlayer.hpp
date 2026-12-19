#pragma once

#include "AudioDevice.hpp"
#include "gmx/SoundSources.hpp"
#include "scene/Sound.hpp"

#include <types/types.h>

#include <memory>
#include <span>
#include <vector>

namespace openhotline {

// Mixes short recordings. Sounds overlap, as in GMX.
class SoundPlayer {
public:
  // The device must outlive the player. A silent device makes a silent player.
  SoundPlayer(const AudioDevice& device, const std::vector<SoundSource>& sources);
  ~SoundPlayer();
  SoundPlayer(const SoundPlayer&) = delete;
  SoundPlayer& operator=(const SoundPlayer&) = delete;

  // The volume is a share of the recorded one.
  void play(std::span<const Sound> sounds, f32 volume = 1);
  // Cuts a recording off.
  void stop(Sound sound);
  // Call this in every frame. The sound starts again at its end until the volume is zero.
  void loop(Sound sound, f32 volume);

private:
  struct Mixer;
  std::unique_ptr<Mixer> mixer_;
};

}
