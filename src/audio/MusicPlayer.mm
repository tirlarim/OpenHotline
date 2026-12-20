#include "MusicPlayer.hpp"

#include <logger/Logger.hpp>

#include <chrono>

namespace oh {

// Belongs to the queue of the engine.
struct MusicPlayer::Deck : std::enable_shared_from_this<Deck> {
  using Clock = std::chrono::steady_clock;

  const AudioEngine& engine;
  AVAudioPlayerNode* player = nil;
  AVAudioFile* file = nil;
  // Tells the rounds of this start from those that a stop has cut off.
  u64 start = 0;
  // When the track would have begun if nothing had interrupted it. Empty until it is heard.
  std::optional<Clock::time_point> began;

  explicit Deck(const AudioEngine& output) : engine(output) {}

  void change(const std::filesystem::path& path) {
    began.reset();
    file = nil;
    if (!path.empty()) {
      NSError* error = nil;
      file = [[AVAudioFile alloc] initForReading:[NSURL fileURLWithFileSystemRepresentation:path.c_str() isDirectory:NO relativeToURL:nil] error:&error];
      // A missing track must not end the game.
      if (!file) tlr::Logger::warning("Could not open the music {}: {}", path.string(), error.localizedDescription.UTF8String);
    }
    begin();
  }

  // A track that was interrupted goes on where it would be now.
  void begin() {
    ++start;
    [player stop];
    if (!file || file.length == 0) return;
    const auto now = Clock::now();
    const std::chrono::duration<f64> heard = now - began.value_or(now);
    queueRound(static_cast<AVAudioFramePosition>(heard.count() * file.processingFormat.sampleRate) % file.length);
    // One more round always waits behind the one that plays, so there is no gap between them.
    queueRound(0);
    if (engine.startPlayer(player) && !began) began = now;
  }

  void queueRound(AVAudioFramePosition from) {
    const std::weak_ptr<Deck> weak = weak_from_this();
    const auto queue = engine.queue();
    const auto current = start;
    [player scheduleSegment:file startingFrame:from frameCount:static_cast<AVAudioFrameCount>(file.length - from) atTime:nil
     completionCallbackType:AVAudioPlayerNodeCompletionDataConsumed completionHandler:^(AVAudioPlayerNodeCompletionCallbackType) {
      dispatch_async(queue, ^{
        if (const auto deck = weak.lock(); deck && deck->start == current) deck->queueRound(0);
      });
    }];
  }
};

MusicPlayer::MusicPlayer(const AudioEngine& engine, MusicFiles files)
    : queue_(engine.queue()), files_(std::move(files)), deck_(std::make_shared<Deck>(engine)) {
  const auto deck = deck_;
  dispatch_async(queue_, ^{
    deck->player = deck->engine.addPlayer();
    deck->engine.whenStarted([deck] { deck->begin(); });
  });
}

MusicPlayer::~MusicPlayer() = default;

void MusicPlayer::play(std::optional<Music> music, f32 volume) {
  const auto deck = deck_;
  if (volume != volume_) {
    volume_ = volume;
    dispatch_async(queue_, ^{ deck->player.volume = volume; });
  }
  if (music == music_) return;
  music_ = music;
  const auto path = music ? files_[static_cast<usize>(*music)] : std::filesystem::path();
  dispatch_async(queue_, ^{ deck->change(path); });
}

}
