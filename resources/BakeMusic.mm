// Turns a music file of the original game into AAC, which every Apple system can decode.
// Core Audio does not read Ogg Vorbis in the simulator of iOS 27.2. On macOS it cuts up to 128 frames off, so a loop gets shorter.
#include "errors/RuntimeError.hpp"

#include <logger/Logger.hpp>
#include <types/types.h>

#import <AVFAudio/AVFAudio.h>

#include <vorbis/vorbisfile.h>

#include <algorithm>
#include <filesystem>
#include <memory>

namespace fs = std::filesystem;

namespace oh {
namespace {

// The tracks are lossy already. At this rate the second encoder adds no errors that can be heard.
constexpr i32 bitRate = 256'000;
constexpr i32 chunkFrames = 4'096;

struct VorbisClose {
  void operator()(OggVorbis_File* file) const {
    ov_clear(file);
    delete file;
  }
};
using VorbisFile = std::unique_ptr<OggVorbis_File, VorbisClose>;

VorbisFile openVorbis(const fs::path& path) {
  auto file = std::make_unique<OggVorbis_File>();
  if (const auto error = ov_fopen(path.c_str(), file.get()); error != 0) {
    throw RuntimeError("Could not open {} (Vorbis error {})", path.string(), error);
  }
  return VorbisFile(file.release());
}

NSURL* fileUrl(const fs::path& path) {
  return [NSURL fileURLWithFileSystemRepresentation:path.c_str() isDirectory:NO relativeToURL:nil];
}

RuntimeError audioError(const char* operation, const fs::path& path, NSError* error) {
  return RuntimeError("{} {}: {}", operation, path.string(), error.description.UTF8String);
}

// Returns the number of frames in the track.
i64 encode(OggVorbis_File& source, const fs::path& input, const fs::path& output) {
  const auto& info = *ov_info(&source, -1);
  NSDictionary* settings = @{
    AVFormatIDKey: @(kAudioFormatMPEG4AAC),
    AVSampleRateKey: @(info.rate),
    AVNumberOfChannelsKey: @(info.channels),
    AVEncoderBitRateKey: @(bitRate),
    AVEncoderBitRateStrategyKey: AVAudioBitRateStrategy_VariableConstrained,
    AVEncoderAudioQualityKey: @(AVAudioQualityMax),
  };
  NSError* error = nil;
  auto* file = [[AVAudioFile alloc] initForWriting:fileUrl(output) settings:settings commonFormat:AVAudioPCMFormatFloat32 interleaved:NO error:&error];
  if (!file) throw audioError("Could not create", output, error);
  auto* buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:chunkFrames];

  i64 total = 0;
  for (;;) {
    f32** samples = nullptr;
    i32 section = 0;
    const auto frames = ov_read_float(&source, &samples, chunkFrames, &section);
    if (frames < 0) throw RuntimeError("{} is damaged (Vorbis error {})", input.string(), frames);
    if (frames == 0) break;
    for (i32 channel = 0; channel < info.channels; ++channel) std::copy_n(samples[channel], frames, buffer.floatChannelData[channel]);
    buffer.frameLength = static_cast<AVAudioFrameCount>(frames);
    if (![file writeFromBuffer:buffer error:&error]) throw audioError("Could not write", output, error);
    total += frames;
  }
  [file close];
  return total;
}

void bakeMusic(const fs::path& input, const fs::path& output) {
  const auto source = openVorbis(input);
  fs::create_directories(output.parent_path());
  const auto frames = encode(*source, input, output);

  // A track that is longer or shorter than the original has an audible seam in its loop.
  NSError* error = nil;
  auto* file = [[AVAudioFile alloc] initForReading:fileUrl(output) error:&error];
  if (!file) throw audioError("Could not read", output, error);
  if (file.length != frames || frames == 0) throw RuntimeError("{} has {} frames instead of {}", output.string(), file.length, frames);
}

}
}

i32 main(i32 argc, char* argv[]) try {
  if (argc != 3) throw oh::RuntimeError("Usage: bake_openhotline_music TRACK.ogg TRACK.m4a");
  @autoreleasepool {
    oh::bakeMusic(argv[1], argv[2]);
  }
  return 0;
} catch (const std::exception& error) {
  tlr::Logger::critical("Could not bake the music: {}", error.what());
  return 1;
}
