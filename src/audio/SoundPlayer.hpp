#pragma once

#include "AudioEngine.hpp"
#include "gmx/SoundSources.hpp"
#include "scene/Sound.hpp"

#include <types/types.h>

#include <memory>
#include <span>
#include <vector>

namespace oh {

// Plays short recordings. Sounds overlap, as in GMX.
class SoundPlayer {
public:
  // The engine must outlive the player.
  SoundPlayer(const AudioEngine& engine, const std::vector<SoundSource>& sources);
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
  struct Voices;

  dispatch_queue_t queue_;
  std::shared_ptr<Voices> voices_;
  // The last call of loop.
  Sound looping_ = Sound::Count;
  f32 loopVolume_ = 0;
};

}
