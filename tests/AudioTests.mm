#include "TestSupport.hpp"
#include "audio/AudioEngine.hpp"
#include "audio/MusicPlayer.hpp"
#include "audio/SoundPlayer.hpp"
#include "gmx/SoundSources.hpp"

#include <numeric>
#include <thread>

namespace oh::test {
namespace {

using Samples = std::vector<f32>;

constexpr u32 blockFrames = 512;
constexpr f32 sampleRate = 44'100;

AVAudioEngine* engineInMemory() {
  auto* engine = [[AVAudioEngine alloc] init];
  NSError* error = nil;
  if (![engine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline format:AudioEngine::format()
                       maximumFrameCount:blockFrames error:&error]) throw RuntimeError("{}", error.description.UTF8String);
  return engine;
}

Samples decode(const std::filesystem::path& path) {
  NSError* error = nil;
  auto* file = [[AVAudioFile alloc] initForReading:[NSURL fileURLWithPath:@(path.c_str())] error:&error];
  if (!file) throw RuntimeError("{}", error.description.UTF8String);
  auto* buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:static_cast<AVAudioFrameCount>(file.length)];
  if (![file readIntoBuffer:buffer error:&error]) throw RuntimeError("{}", error.description.UTF8String);
  return {buffer.floatChannelData[0], buffer.floatChannelData[0] + buffer.frameLength};
}

f32 loudest(std::span<const f32> samples) {
  f32 peak = 0;
  for (const auto sample : samples) peak = std::max(peak, std::abs(sample));
  return peak;
}

// The average error between two pieces of the same length.
f64 difference(std::span<const f32> a, std::span<const f32> b) {
  const auto sum = std::transform_reduce(a.begin(), a.end(), b.begin(), 0.0, std::plus(), [](f64 x, f64 y) { return (x - y) * (x - y); });
  return std::sqrt(sum / static_cast<f64>(a.size()));
}

// Plays into memory, so the tests need no output device and make no noise.
class AudioTest : public MetroTest {
protected:
  AVAudioEngine* output = engineInMemory();
  AudioEngine audio{output};

  // Waits until the engine has done everything that the game asked for.
  void settle() const {
    dispatch_sync(audio.queue(), ^{});
    // The players take new clips on a thread of their own.
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }

  // The left channel.
  Samples render(f32 seconds) const {
    Samples samples;
    auto* block = [[AVAudioPCMBuffer alloc] initWithPCMFormat:output.manualRenderingFormat frameCapacity:blockFrames];
    while (samples.size() < static_cast<usize>(seconds * sampleRate)) {
      NSError* error = nil;
      if ([output renderOffline:blockFrames toBuffer:block error:&error] != AVAudioEngineManualRenderingStatusSuccess) {
        throw RuntimeError("Could not render: {}", error ? error.description.UTF8String : "no data");
      }
      samples.insert(samples.end(), block.floatChannelData[0], block.floatChannelData[0] + block.frameLength);
    }
    return samples;
  }

  Samples hear(f32 seconds) const {
    settle();
    return render(seconds);
  }
};

TEST_F(AudioTest, EveryTrackPlays) {
  const auto files = findGmxMusic(rooms);
  MusicPlayer music(audio, files);
  audio.start();
  for (usize track = 0; track < files.size(); ++track) {
    music.play(static_cast<Music>(track), 1);
    EXPECT_GT(loudest(hear(5)), 0.05F) << files[track];
  }
  music.play(std::nullopt, 1);
  hear(0.1F);
  EXPECT_EQ(loudest(hear(0.5F)), 0);
}

TEST_F(AudioTest, TrackLoopsWithoutAGap) {
  const auto files = findGmxMusic(rooms);
  const auto track = decode(files[static_cast<usize>(Music::TurfIntro)]);
  MusicPlayer music(audio, files);
  audio.start();
  music.play(Music::TurfIntro, 1);
  const auto length = static_cast<f32>(track.size()) / sampleRate;
  auto heard = hear(length * 1.5F);
  // The third round joins the queue after the first one. In memory it has much less time for that than in the game.
  heard.append_range(hear(length * 0.5F + 5));

  // The player begins a moment after the engine.
  const std::span piece(track.data() + 400'000, 4'000);
  usize delay = 0;
  f64 best = 1;
  for (usize frames = 0; frames < 20 * blockFrames; ++frames) {
    const auto error = difference(piece, std::span(heard).subspan(400'000 + frames, piece.size()));
    if (error < best) std::tie(best, delay) = std::pair(error, frames);
  }
  ASSERT_LT(best, 0.001);
  // The second and the third round, from shortly before the seams.
  for (const usize round : {1, 2}) {
    const auto seam = delay + round * track.size();
    EXPECT_LT(difference(std::span(track).last(20'000), std::span(heard).subspan(seam - 20'000, 20'000)), 0.005) << round;
    EXPECT_LT(difference(std::span(track).first(20'000), std::span(heard).subspan(seam, 20'000)), 0.005) << round;
  }
}

TEST_F(AudioTest, MusicFollowsItsVolume) {
  MusicPlayer music(audio, findGmxMusic(rooms));
  audio.start();
  music.play(Music::Hotline, 1);
  EXPECT_GT(loudest(hear(3)), 0.1F);
  music.play(Music::Hotline, 0);
  hear(0.1F);
  EXPECT_EQ(loudest(hear(1)), 0);
}

// The engine has the same state after new headphones.
TEST_F(AudioTest, EverythingGoesOnAfterAChangeOfTheOutput) {
  MusicPlayer music(audio, findGmxMusic(rooms));
  audio.start();
  music.play(Music::Hotline, 1);
  ASSERT_GT(loudest(hear(3)), 0.1F);
  [output stop];
  [NSNotificationCenter.defaultCenter postNotificationName:AVAudioEngineConfigurationChangeNotification object:output];
  EXPECT_GT(loudest(hear(3)), 0.1F);

  music.play(std::nullopt, 1);
  SoundPlayer sounds(audio, loadGmxSounds(rooms));
  sounds.loop(Sound::Siren, 1);
  settle();
  [output stop];
  [NSNotificationCenter.defaultCenter postNotificationName:AVAudioEngineConfigurationChangeNotification object:output];
  EXPECT_GT(loudest(hear(1)), 0.01F) << "The siren must go on";
  sounds.loop(Sound::Siren, 0);
  hear(0.1F);
  EXPECT_EQ(loudest(hear(0.5F)), 0);
  sounds.play(std::array{Sound::Shotgun});
  EXPECT_GT(loudest(hear(1)), 0.01F);
}

TEST_F(AudioTest, SoundsKeepTheirRecordedVolume) {
  const auto sources = loadGmxSounds(rooms);
  SoundPlayer sounds(audio, sources);
  audio.start();
  hear(0.1F);
  for (const auto& source : sources) {
    if (source.length > 0 || std::ranges::count(sources, source.sound, &SoundSource::sound) > 1) continue;
    // Its file has half the rate, and the samples in between are louder than the recorded ones.
    if (source.sound == Sound::PickUp) continue;
    const auto recording = decode(source.file);
    sounds.play(std::array{source.sound});
    const auto heard = hear(static_cast<f32>(recording.size()) / sampleRate + 0.2F);
    const auto expected = loudest(recording) * source.volume;
    EXPECT_NEAR(loudest(heard), expected, 0.05F * expected + 0.002F) << source.file;
  }
}

TEST_F(AudioTest, SoundsOverlapAndStop) {
  SoundPlayer sounds(audio, loadGmxSounds(rooms));
  audio.start();
  hear(0.1F);
  sounds.play(std::array{Sound::Alarm});
  const auto alone = loudest(hear(0.5F));
  ASSERT_GT(alone, 0.01F);
  sounds.stop(Sound::Shotgun);
  EXPECT_GT(loudest(hear(0.5F)), 0.01F) << "Another sound goes on";
  sounds.stop(Sound::Alarm);
  hear(0.1F);
  EXPECT_EQ(loudest(hear(0.5F)), 0);

  // More sounds than voices. Afterwards every voice must be free again.
  for (i32 shot = 0; shot < 100; ++shot) sounds.play(std::array{Sound::Shotgun, Sound::Rifle}, 0.05F);
  EXPECT_GT(loudest(hear(5)), 0);
  hear(5);
  EXPECT_EQ(loudest(hear(0.1F)), 0);
  sounds.play(std::array{Sound::Shotgun});
  EXPECT_GT(loudest(hear(1)), 0.01F);
}

TEST_F(AudioTest, ASilentGameKeepsNoSounds) {
  SoundPlayer sounds(audio, loadGmxSounds(rooms));
  MusicPlayer music(audio, findGmxMusic(rooms));
  for (i32 shot = 0; shot < 100; ++shot) sounds.play(std::array{Sound::Shotgun});
  settle();
  audio.start();
  EXPECT_EQ(loudest(hear(1)), 0) << "Old shots must not be heard at once when an output appears";
}

}
}
