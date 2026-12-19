#include "SoundPlayer.hpp"

#include "errors/RuntimeError.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_stdinc.h>

#include <logger/Logger.hpp>

#include <algorithm>
#include <array>
#include <random>

namespace openhotline {
namespace {

// More sounds at once would only be noise. The oldest voice makes room for a new one.
constexpr usize voiceLimit = 24;

struct SamplesDelete {
  void operator()(u8* samples) const { SDL_free(samples); }
};

struct Clip {
  SDL_AudioSpec format{};
  std::unique_ptr<u8, SamplesDelete> samples;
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
  if (source.length > 0) {
    const auto frames = static_cast<i32>(source.length * static_cast<f32>(clip.format.freq));
    clip.size = std::min(clip.size, frames * static_cast<i32>(SDL_AUDIO_FRAMESIZE(clip.format)));
  }
  return clip;
}

}

struct SoundPlayer::Mixer {
  std::array<std::vector<Clip>, static_cast<usize>(Sound::Count)> clips;
  std::vector<AudioStream> voices;
  // What each voice has played last.
  std::vector<Sound> playing;
  // Plays one sound that goes on, such as a siren.
  AudioStream loop;
  usize oldest = 0;
  std::mt19937 random{std::random_device{}()};

  // An idle voice has played everything that was put into it.
  usize voice() {
    for (usize index = 0; index < voices.size(); ++index) {
      if (SDL_GetAudioStreamAvailable(voices[index].get()) <= 0) return index;
    }
    const auto index = oldest;
    oldest = (oldest + 1) % voices.size();
    SDL_ClearAudioStream(voices[index].get());
    return index;
  }

  void play(Sound sound, const Clip& clip, f32 volume) {
    const auto index = voice();
    playing[index] = sound;
    auto* const stream = voices[index].get();
    if (!SDL_SetAudioStreamFormat(stream, &clip.format, nullptr) || !SDL_SetAudioStreamGain(stream, clip.volume * volume) ||
        !SDL_PutAudioStreamData(stream, clip.samples.get(), clip.size) || !SDL_FlushAudioStream(stream)) {
      tlr::Logger::warning("Could not play a sound: {}", SDL_GetError());
    }
  }
};

SoundPlayer::SoundPlayer(const AudioDevice& device, const std::vector<SoundSource>& sources) {
  if (!device.id()) return;
  auto mixer = std::make_unique<Mixer>();
  for (const auto& source : sources) mixer->clips[static_cast<usize>(source.sound)].push_back(loadClip(source));
  const SDL_AudioSpec silence{SDL_AUDIO_S16, 1, 44'100};
  for (usize index = 0; index < voiceLimit; ++index) {
    mixer->voices.emplace_back(SDL_CreateAudioStream(&silence, &silence));
    if (!mixer->voices.back() || !SDL_BindAudioStream(device.id(), mixer->voices.back().get())) {
      throw RuntimeError("Could not create a sound voice: {}", SDL_GetError());
    }
  }
  mixer->playing.resize(voiceLimit, Sound::Count);
  mixer->loop.reset(SDL_CreateAudioStream(&silence, &silence));
  if (!mixer->loop || !SDL_BindAudioStream(device.id(), mixer->loop.get())) throw RuntimeError("Could not create a sound voice: {}", SDL_GetError());
  mixer_ = std::move(mixer);
}

SoundPlayer::~SoundPlayer() = default;

void SoundPlayer::play(std::span<const Sound> sounds, f32 volume) {
  if (!mixer_) return;
  for (const auto sound : sounds) {
    const auto& clips = mixer_->clips[static_cast<usize>(sound)];
    if (clips.empty()) continue;
    mixer_->play(sound, clips[std::uniform_int_distribution<usize>(0, clips.size() - 1)(mixer_->random)], volume);
  }
}

void SoundPlayer::stop(Sound sound) {
  if (!mixer_) return;
  for (usize index = 0; index < mixer_->voices.size(); ++index) {
    if (mixer_->playing[index] != sound) continue;
    mixer_->playing[index] = Sound::Count;
    SDL_ClearAudioStream(mixer_->voices[index].get());
  }
}

void SoundPlayer::loop(Sound sound, f32 volume) {
  if (!mixer_) return;
  auto* const stream = mixer_->loop.get();
  const auto waiting = SDL_GetAudioStreamQueued(stream);
  if (volume <= 0) {
    if (waiting > 0) SDL_ClearAudioStream(stream);
    return;
  }
  const auto& clips = mixer_->clips[static_cast<usize>(sound)];
  if (clips.empty()) return;
  const auto& clip = clips.front();
  // One more round always waits behind the one that plays, so there is no gap between them.
  if (!SDL_SetAudioStreamFormat(stream, &clip.format, nullptr) || !SDL_SetAudioStreamGain(stream, clip.volume * volume) ||
      (waiting < clip.size && !SDL_PutAudioStreamData(stream, clip.samples.get(), clip.size))) {
    tlr::Logger::warning("Could not play a sound: {}", SDL_GetError());
  }
}

}
