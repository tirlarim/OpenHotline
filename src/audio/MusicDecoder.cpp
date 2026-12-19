#include "MusicDecoder.hpp"

#include "errors/RuntimeError.hpp"

#include <AudioToolbox/ExtendedAudioFile.h>

namespace openhotline {
namespace {

void check(OSStatus status, const char* operation, const std::filesystem::path& file) {
  if (status != noErr) throw RuntimeError("{} {} (Core Audio error {})", operation, file.string(), status);
}

struct FileClose {
  void operator()(ExtAudioFileRef file) const { ExtAudioFileDispose(file); }
};

}

struct MusicDecoder::File {
  std::unique_ptr<OpaqueExtAudioFile, FileClose> reference;
};

MusicDecoder::MusicDecoder(const std::filesystem::path& path) : file_(std::make_unique<File>()) {
  const auto& name = path.native();
  const std::unique_ptr<const __CFURL, decltype(&CFRelease)> url(
      CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(name.data()),
                                              static_cast<CFIndex>(name.size()), false), &CFRelease);
  if (!url) throw RuntimeError("Invalid music path: {}", name);
  ExtAudioFileRef file = nullptr;
  check(ExtAudioFileOpenURL(url.get(), &file), "Could not open the music", path);
  file_->reference.reset(file);

  constexpr UInt32 frameBytes = channels * sizeof(f32);
  const AudioStreamBasicDescription format{
      .mSampleRate = sampleRate, .mFormatID = kAudioFormatLinearPCM,
      .mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked,
      .mBytesPerPacket = frameBytes, .mFramesPerPacket = 1, .mBytesPerFrame = frameBytes,
      .mChannelsPerFrame = channels, .mBitsPerChannel = 8 * sizeof(f32)};
  check(ExtAudioFileSetProperty(file, kExtAudioFileProperty_ClientDataFormat, sizeof(format), &format),
        "Could not decode the music", path);
}

MusicDecoder::~MusicDecoder() = default;

bool MusicDecoder::read(std::span<f32> samples) {
  bool restarted = false;
  while (!samples.empty()) {
    auto frames = static_cast<UInt32>(samples.size() / channels);
    AudioBufferList buffers{
        .mNumberBuffers = 1,
        .mBuffers = {{.mNumberChannels = channels, .mDataByteSize = static_cast<UInt32>(samples.size_bytes()),
                      .mData = samples.data()}}};
    if (ExtAudioFileRead(file_->reference.get(), &frames, &buffers) != noErr) return false;
    if (frames > 0) {
      samples = samples.subspan(frames * channels);
      restarted = false;
      continue;
    }
    // Two ends in a row mean that the file has no samples.
    if (restarted || ExtAudioFileSeek(file_->reference.get(), 0) != noErr) return false;
    restarted = true;
  }
  return true;
}

}
