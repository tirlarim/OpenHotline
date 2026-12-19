#pragma once

#include "AudioDevice.hpp"
#include "gmx/SoundSources.hpp"
#include "scene/Sound.hpp"

#include <types/types.h>

#include <memory>
#include <optional>

namespace openhotline {

// Plays one looping track at a time.
class MusicPlayer {
public:
  // The device must outlive the player. A silent device makes a silent player.
  MusicPlayer(const AudioDevice& device, MusicFiles files);
  ~MusicPlayer();
  MusicPlayer(const MusicPlayer&) = delete;
  MusicPlayer& operator=(const MusicPlayer&) = delete;

  // Call this in every frame. The track starts from its beginning when it differs from the last call.
  void play(std::optional<Music> music, f32 volume);

private:
  struct Track;

  SDL_AudioDeviceID device_;
  MusicFiles files_;
  std::optional<Music> music_;
  std::unique_ptr<Track> track_;
};

}
