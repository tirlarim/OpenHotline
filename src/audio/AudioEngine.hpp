#pragma once

#include <types/types.h>

#import <AVFAudio/AVFAudio.h>

#include <functional>
#include <memory>

namespace oh {

// Mixes everything that plays and sends it to the default output.
// Only one serial queue touches AVAudioEngine, its players and their state. Starting a player waits for the next cycle of
// the device, about 10 ms, and a frame of the game has no time for that.
class AudioEngine {
public:
  // What every player takes. One format lets the engine convert the sum to the rate of the device, and not each player.
  static AVAudioFormat* format();

  // The engine is silent until it starts. A test gives an engine that renders into memory.
  explicit AudioEngine(AVAudioEngine* engine = [[AVAudioEngine alloc] init]);
  ~AudioEngine();
  AudioEngine(const AudioEngine&) = delete;
  AudioEngine& operator=(const AudioEngine&) = delete;

  // Call this after all players are there. Without an output the game stays silent until one appears.
  void start();

  // The rest is for the players. Work on the queue ends before the engine does.
  dispatch_queue_t queue() const { return queue_; }
  // Call these only on the queue.
  AVAudioPlayerNode* addPlayer() const;
  // The engine also starts again after a change of the output. Then the players must stop and begin anew.
  void whenStarted(std::function<void()> function) const;
  // Returns false while the engine does not run. Then the player gets its turn in whenStarted.
  bool startPlayer(AVAudioPlayerNode* player) const;

private:
  struct State;
  std::shared_ptr<State> state_;
  dispatch_queue_t queue_;
  id observer_;
};

}
