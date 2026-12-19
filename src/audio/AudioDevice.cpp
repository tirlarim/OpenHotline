#include "AudioDevice.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>

#include <logger/Logger.hpp>

namespace openhotline {

AudioDevice::AudioDevice() {
  if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    id_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (id_ != 0) return;
    tlr::Logger::warning("The game has no sound: {}", SDL_GetError());
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return;
  }
  tlr::Logger::warning("The game has no sound: {}", SDL_GetError());
}

AudioDevice::~AudioDevice() {
  if (id_ == 0) return;
  SDL_CloseAudioDevice(id_);
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

}
