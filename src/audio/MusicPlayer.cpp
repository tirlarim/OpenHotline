#include "MusicPlayer.hpp"

#include "MusicDecoder.hpp"
#include "errors/RuntimeError.hpp"

#include <SDL3/SDL_error.h>

#include <logger/Logger.hpp>

#include <array>

namespace openhotline {

// SDL asks for samples from its audio thread, so loading a room or resizing the window cannot interrupt the music.
struct MusicPlayer::Track {
  MusicDecoder decoder;
  std::array<f32, 8'192> samples{};
  f32 volume = 1;
  // Destroyed first, which waits for a running callback.
  AudioStream stream;

  Track(const std::filesystem::path& file, SDL_AudioDeviceID device) : decoder(file) {
    const SDL_AudioSpec format{SDL_AUDIO_F32, MusicDecoder::channels, MusicDecoder::sampleRate};
    stream.reset(SDL_CreateAudioStream(&format, &format));
    if (!stream || !SDL_SetAudioStreamGetCallback(stream.get(), &Track::refill, this) ||
        !SDL_BindAudioStream(device, stream.get())) {
      throw RuntimeError("Could not start the music: {}", SDL_GetError());
    }
  }

  static void SDLCALL refill(void* userdata, SDL_AudioStream* stream, i32 needed, i32) {
    auto& track = *static_cast<Track*>(userdata);
    constexpr auto bytes = static_cast<i32>(sizeof(track.samples));
    for (; needed > 0; needed -= bytes) {
      if (!track.decoder.read(track.samples) || !SDL_PutAudioStreamData(stream, track.samples.data(), bytes)) return;
    }
  }
};

MusicPlayer::MusicPlayer(const AudioDevice& device, MusicFiles files) : device_(device.id()), files_(std::move(files)) {}

MusicPlayer::~MusicPlayer() = default;

void MusicPlayer::play(std::optional<Music> music, f32 volume) {
  if (device_ == 0) return;
  if (music != music_) {
    music_ = music;
    track_.reset();
    if (!music) return;
    try {
      track_ = std::make_unique<Track>(files_[static_cast<usize>(*music)], device_);
    } catch (const RuntimeError& error) {
      // A missing track must not end the game.
      tlr::Logger::warning("{}", error.message());
    }
  }
  if (!track_ || track_->volume == volume) return;
  track_->volume = volume;
  if (!SDL_SetAudioStreamGain(track_->stream.get(), volume)) tlr::Logger::warning("Could not set the music volume: {}", SDL_GetError());
}

}
