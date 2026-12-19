#pragma once

#include <types/types.h>

#include <filesystem>
#include <memory>
#include <span>

namespace openhotline {

// Reads a music file as an endless loop of interleaved stereo samples at 44.1 kHz.
// Core Audio decodes it in small pieces, so a track never sits in memory as a whole.
class MusicDecoder {
public:
  static constexpr i32 sampleRate = 44'100;
  static constexpr i32 channels = 2;

  explicit MusicDecoder(const std::filesystem::path& file);
  ~MusicDecoder();
  MusicDecoder(const MusicDecoder&) = delete;
  MusicDecoder& operator=(const MusicDecoder&) = delete;

  // Fills the span, which holds whole frames, and starts over at the end of the track.
  // Returns false if the file cannot be read any further.
  bool read(std::span<f32> samples);

private:
  struct File;
  std::unique_ptr<File> file_;
};

}
