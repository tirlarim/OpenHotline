#include "SoundPlayer.hpp"
#include "errors/RuntimeError.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <utility>

namespace oh {
namespace {

// More sounds at once would only be noise. The oldest voice makes room for a new one.
constexpr usize voiceLimit = 24;
// A sound is in memory as a whole. The longest one has less than ten seconds.
constexpr f64 secondsLimit = 60;
constexpr AVAudioFramePosition frameLimit = 12'000'000;

RuntimeError clipError(const SoundSource& source, NSError* error) {
  return RuntimeError("Could not load the sound {}: {}", source.file.string(), error ? error.localizedDescription.UTF8String : "it is empty");
}

// Returns the recording in the format of the engine, with its own volume. A change of the volume of a player takes a
// moment, which would be heard at the start of a shot, so the players only have the volume from the options.
AVAudioPCMBuffer* loadClip(const SoundSource& source) {
  NSError* error = nil;
  auto* url = [NSURL fileURLWithFileSystemRepresentation:source.file.c_str() isDirectory:NO relativeToURL:nil];
  auto* file = [[AVAudioFile alloc] initForReading:url error:&error];
  if (!file || file.length == 0) throw clipError(source, error);
  if (file.length > frameLimit || static_cast<f64>(file.length) > secondsLimit * file.processingFormat.sampleRate) {
    throw RuntimeError("The sound {} is too long", source.file.string());
  }
  auto* recording = [[AVAudioPCMBuffer alloc] initWithPCMFormat:file.processingFormat frameCapacity:static_cast<AVAudioFrameCount>(file.length)];
  if (![file readIntoBuffer:recording error:&error]) throw clipError(source, error);

  auto* const format = AudioEngine::format();
  const auto frames = static_cast<f64>(recording.frameLength) * format.sampleRate / recording.format.sampleRate;
  auto* clip = [[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:static_cast<AVAudioFrameCount>(std::ceil(frames))];
  auto* converter = [[AVAudioConverter alloc] initFromFormat:recording.format toFormat:format];
  __block bool taken = false;
  const auto status = [converter convertToBuffer:clip error:&error withInputFromBlock:^AVAudioBuffer*(AVAudioPacketCount, AVAudioConverterInputStatus* input) {
    *input = taken ? AVAudioConverterInputStatus_EndOfStream : AVAudioConverterInputStatus_HaveData;
    return std::exchange(taken, true) ? nil : recording;
  }];
  if (status == AVAudioConverterOutputStatus_Error || clip.frameLength == 0) throw clipError(source, error);

  if (source.length > 0) clip.frameLength = std::min(clip.frameLength, static_cast<AVAudioFrameCount>(source.length * format.sampleRate));
  for (AVAudioChannelCount channel = 0; channel < format.channelCount; ++channel) {
    std::for_each_n(clip.floatChannelData[channel], clip.frameLength, [&](f32& sample) { sample *= source.volume; });
  }
  return clip;
}

AVAudioPCMBuffer* makeSilence() {
  auto* silence = [[AVAudioPCMBuffer alloc] initWithPCMFormat:AudioEngine::format() frameCapacity:1];
  silence.frameLength = 1;
  return silence;
}

struct Voice {
  AVAudioPlayerNode* player = nil;
  // What it has played last, and when, as a count of sounds.
  Sound sound = Sound::Count;
  u64 order = 0;
  // Clips that have not ended yet.
  i32 playing = 0;
};

}

// Belongs to the queue of the engine.
struct SoundPlayer::Voices : std::enable_shared_from_this<Voices> {
  const AudioEngine& engine;
  std::array<std::vector<AVAudioPCMBuffer*>, static_cast<usize>(Sound::Count)> clips;
  std::array<Voice, voiceLimit> voices;
  u64 played = 0;
  // Plays one sound that goes on, such as a siren.
  AVAudioPlayerNode* loop = nil;
  AVAudioPCMBuffer* looping = nil;
  // Takes the place of a sound that must end.
  AVAudioPCMBuffer* silence = makeSilence();
  std::mt19937 random{std::random_device{}()};

  explicit Voices(const AudioEngine& output) : engine(output) {}

  void addPlayers() {
    for (auto& voice : voices) voice.player = engine.addPlayer();
    loop = engine.addPlayer();
  }

  // All players run all the time, because a start takes too long for a shot. An empty one is silent.
  void begin() {
    [loop stop];
    if (looping) [loop scheduleBuffer:looping atTime:nil options:AVAudioPlayerNodeBufferLoops completionHandler:nil];
    engine.startPlayer(loop);
    for (auto& voice : voices) {
      [voice.player stop];
      engine.startPlayer(voice.player);
    }
  }

  void play(Sound sound, f32 volume) {
    const auto& choices = clips[static_cast<usize>(sound)];
    // While there is no output, the sounds must not wait for one.
    if (choices.empty() || !loop.playing) return;
    auto* const clip = choices[std::uniform_int_distribution<usize>(0, choices.size() - 1)(random)];
    // A free voice if there is one, and otherwise the oldest.
    const auto index = static_cast<usize>(std::ranges::min_element(voices, {}, [](const Voice& voice) {
      return std::pair(voice.playing > 0, voice.order);
    }) - voices.begin());
    auto& voice = voices[index];
    voice.sound = sound;
    voice.order = ++played;
    ++voice.playing;
    if (voice.player.volume != volume) voice.player.volume = volume;
    const std::weak_ptr<Voices> weak = weak_from_this();
    const auto queue = engine.queue();
    [voice.player scheduleBuffer:clip atTime:nil options:AVAudioPlayerNodeBufferInterrupts
          completionCallbackType:AVAudioPlayerNodeCompletionDataRendered completionHandler:^(AVAudioPlayerNodeCompletionCallbackType) {
      dispatch_async(queue, ^{
        if (const auto mixer = weak.lock()) --mixer->voices[index].playing;
      });
    }];
  }

  void cut(AVAudioPlayerNode* player) const {
    [player scheduleBuffer:silence atTime:nil options:AVAudioPlayerNodeBufferInterrupts completionHandler:nil];
  }

  void stop(Sound sound) {
    for (auto& voice : voices) {
      if (voice.sound != sound) continue;
      voice.sound = Sound::Count;
      if (voice.playing > 0) cut(voice.player);
    }
  }

  void setLoop(Sound sound, f32 volume) {
    const auto& choices = clips[static_cast<usize>(sound)];
    auto* const clip = volume > 0 && !choices.empty() ? choices.front() : nil;
    loop.volume = volume;
    if (clip == looping) return;
    looping = clip;
    if (!clip) cut(loop);
    else [loop scheduleBuffer:clip atTime:nil options:AVAudioPlayerNodeBufferLoops | AVAudioPlayerNodeBufferInterrupts completionHandler:nil];
  }
};

SoundPlayer::SoundPlayer(const AudioEngine& engine, const std::vector<SoundSource>& sources)
    : queue_(engine.queue()), voices_(std::make_shared<Voices>(engine)) {
  for (const auto& source : sources) voices_->clips[static_cast<usize>(source.sound)].push_back(loadClip(source));
  const auto voices = voices_;
  dispatch_async(queue_, ^{
    voices->addPlayers();
    voices->engine.whenStarted([voices] { voices->begin(); });
  });
}

SoundPlayer::~SoundPlayer() = default;

void SoundPlayer::play(std::span<const Sound> sounds, f32 volume) {
  if (sounds.empty()) return;
  const auto voices = voices_;
  const std::vector<Sound> heard(sounds.begin(), sounds.end());
  dispatch_async(queue_, ^{
    for (const auto sound : heard) voices->play(sound, volume);
  });
}

void SoundPlayer::stop(Sound sound) {
  const auto voices = voices_;
  dispatch_async(queue_, ^{ voices->stop(sound); });
}

void SoundPlayer::loop(Sound sound, f32 volume) {
  if (sound == looping_ && volume == loopVolume_) return;
  looping_ = sound;
  loopVolume_ = volume;
  const auto voices = voices_;
  dispatch_async(queue_, ^{ voices->setLoop(sound, volume); });
}

}
