#include "SoundPlayer.hpp"

#include "errors/RuntimeError.hpp"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>

#include <logger/Logger.hpp>

#include <algorithm>
#include <array>
#include <random>

namespace openhotline {
namespace {

// More sounds at once would only be noise. The oldest voice makes room for a new one.
constexpr usize voiceLimit = 24;

struct SdlDelete {
  void operator()(SDL_AudioStream* stream) const { SDL_DestroyAudioStream(stream); }
  void operator()(u8* samples) const { SDL_free(samples); }
};

struct Clip {
  SDL_AudioSpec format{};
  std::unique_ptr<u8, SdlDelete> samples;
  i32 size = 0;
  f32 volume = 1;
};

Clip loadClip(const SoundSource& source) {
  Clip clip{.volume = source.volume};
  u8* samples = nullptr;
  u32 size = 0;
  if (!SDL_LoadWAV(source.file.c_str(), &clip.format, &samples, &size)) {
    throw RuntimeError("Could not load the sound {}: {}", source.file.string(), SDL_GetError());
  }
  clip.samples.reset(samples);
  clip.size = static_cast<i32>(size);
  return clip;
}

}

struct SoundPlayer::Device {
  std::array<std::vector<Clip>, static_cast<usize>(Sound::Count)> clips;
  std::vector<std::unique_ptr<SDL_AudioStream, SdlDelete>> voices;
  usize oldest = 0;
  SDL_AudioDeviceID id = 0;
  std::mt19937 random{std::random_device{}()};

  // An idle voice has played everything that was put into it.
  SDL_AudioStream* voice() {
    for (const auto& stream : voices) {
      if (SDL_GetAudioStreamAvailable(stream.get()) <= 0) return stream.get();
    }
    auto* const stream = voices[oldest].get();
    oldest = (oldest + 1) % voices.size();
    SDL_ClearAudioStream(stream);
    return stream;
  }

  void play(const Clip& clip) {
    auto* const stream = voice();
    if (!SDL_SetAudioStreamFormat(stream, &clip.format, nullptr) || !SDL_SetAudioStreamGain(stream, clip.volume) ||
        !SDL_PutAudioStreamData(stream, clip.samples.get(), clip.size) || !SDL_FlushAudioStream(stream)) {
      tlr::Logger::warning("Could not play a sound: {}", SDL_GetError());
    }
  }
};

SoundPlayer::SoundPlayer(const std::vector<SoundSource>& sources) {
  auto device = std::make_unique<Device>();
  for (const auto& source : sources) device->clips[static_cast<usize>(source.sound)].push_back(loadClip(source));

  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    tlr::Logger::warning("The game has no sound: {}", SDL_GetError());
    return;
  }
  device_ = std::move(device);
  device_->id = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
  const SDL_AudioSpec silence{SDL_AUDIO_S16, 1, 44'100};
  while (device_->id != 0 && device_->voices.size() < voiceLimit) {
    auto* const stream = SDL_CreateAudioStream(&silence, &silence);
    device_->voices.emplace_back(stream);
    if (!stream || !SDL_BindAudioStream(device_->id, stream)) {
      SDL_CloseAudioDevice(device_->id);
      device_->id = 0;
    }
  }
  if (device_->id != 0) return;
  tlr::Logger::warning("The game has no sound: {}", SDL_GetError());
  device_.reset();
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

SoundPlayer::~SoundPlayer() {
  if (!device_) return;
  device_->voices.clear();
  SDL_CloseAudioDevice(device_->id);
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void SoundPlayer::play(std::span<const Sound> sounds) {
  if (!device_) return;
  for (const auto sound : sounds) {
    const auto& clips = device_->clips[static_cast<usize>(sound)];
    if (clips.empty()) continue;
    device_->play(clips[std::uniform_int_distribution<usize>(0, clips.size() - 1)(device_->random)]);
  }
}

}
