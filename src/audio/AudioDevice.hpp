#pragma once

#include <SDL3/SDL_audio.h>

#include <memory>

namespace openhotline {

struct AudioStreamDelete {
  void operator()(SDL_AudioStream* stream) const { SDL_DestroyAudioStream(stream); }
};
using AudioStream = std::unique_ptr<SDL_AudioStream, AudioStreamDelete>;

// The default output. SDL mixes all streams bound to it and follows the system when the output changes.
class AudioDevice {
public:
  // Without an output the device stays silent and logs a warning, so the game still runs.
  AudioDevice();
  ~AudioDevice();
  AudioDevice(const AudioDevice&) = delete;
  AudioDevice& operator=(const AudioDevice&) = delete;

  // Zero for a silent device.
  SDL_AudioDeviceID id() const { return id_; }

private:
  SDL_AudioDeviceID id_ = 0;
};

}
