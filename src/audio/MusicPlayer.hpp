#pragma once

#include "AudioEngine.hpp"
#include "gmx/SoundSources.hpp"
#include "scene/Sound.hpp"

#include <types/types.h>

#include <memory>
#include <optional>

namespace oh {

// Plays one looping track at a time. Core Audio decodes it in small pieces, so a track never sits in memory as a whole.
class MusicPlayer {
public:
  // The engine must outlive the player.
  MusicPlayer(const AudioEngine& engine, MusicFiles files);
  ~MusicPlayer();
  MusicPlayer(const MusicPlayer&) = delete;
  MusicPlayer& operator=(const MusicPlayer&) = delete;

  // Call this in every frame. The track starts from its beginning when it differs from the last call.
  void play(std::optional<Music> music, f32 volume);

private:
  struct Deck;

  dispatch_queue_t queue_;
  MusicFiles files_;
  std::optional<Music> music_;
  f32 volume_ = 1;
  std::shared_ptr<Deck> deck_;
};

}
