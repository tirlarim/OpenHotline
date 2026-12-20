#include "AudioEngine.hpp"

#include "errors/RuntimeError.hpp"

#include <logger/Logger.hpp>

#include <string>
#include <utility>
#include <vector>

namespace oh {

struct AudioEngine::State {
  AVAudioEngine* engine;
  AVAudioMixerNode* mixer = [[AVAudioMixerNode alloc] init];
  std::vector<std::function<void()>> started;
  bool connected = false;
  // So that the log has one line about a missing output and not one for each attempt.
  bool warned = false;

  // AVFAudio reports some errors as Objective-C exceptions, for example when the output disappears in this moment.
  std::string startEngine() {
    @try {
      if ([engine.outputNode outputFormatForBus:0].channelCount == 0) return "there is no output device";
      if (!connected) [engine connect:mixer to:engine.mainMixerNode format:AudioEngine::format()];
      connected = true;
      NSError* error = nil;
      return [engine startAndReturnError:&error] ? std::string() : std::string(error.localizedDescription.UTF8String);
    } @catch (NSException* exception) {
      return exception.reason.UTF8String;
    }
  }

  static void start(const std::shared_ptr<State>& state, dispatch_queue_t queue) {
    // After a change of the output the players say that they play, but nothing is heard until they stop.
    [state->engine stop];
    if (const auto error = state->startEngine(); !error.empty()) {
      if (!std::exchange(state->warned, true)) tlr::Logger::warning("The game has no sound: {}", error);
      const std::weak_ptr<State> weak = state;
      dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), queue, ^{
        if (const auto still = weak.lock(); still && !still->engine.running) start(still, queue);
      });
      return;
    }
    state->warned = false;
    for (const auto& function : state->started) function();
  }
};

AVAudioFormat* AudioEngine::format() {
  static AVAudioFormat* const format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:44'100 channels:2];
  return format;
}

AudioEngine::AudioEngine(AVAudioEngine* engine)
    : state_(std::make_shared<State>(engine)),
      queue_(dispatch_queue_create("org.openhotline.audio", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INTERACTIVE, 0))) {
  [engine attachNode:state_->mixer];
  // The engine stops itself when the output gets another rate or number of channels, such as with new headphones.
  const std::weak_ptr<State> weak = state_;
  const auto queue = queue_;
  observer_ = [NSNotificationCenter.defaultCenter addObserverForName:AVAudioEngineConfigurationChangeNotification object:engine queue:nil
                                                          usingBlock:^(NSNotification*) {
    dispatch_async(queue, ^{
      if (const auto state = weak.lock()) State::start(state, queue);
    });
  }];
}

AudioEngine::~AudioEngine() {
  [NSNotificationCenter.defaultCenter removeObserver:observer_];
  dispatch_sync(queue_, ^{
    state_->started.clear();
    [state_->engine stop];
  });
}

void AudioEngine::start() {
  const auto state = state_;
  const auto queue = queue_;
  dispatch_async(queue_, ^{ State::start(state, queue); });
}

void AudioEngine::whenStarted(std::function<void()> function) const {
  state_->started.push_back(std::move(function));
}

AVAudioPlayerNode* AudioEngine::addPlayer() const {
  auto* player = [[AVAudioPlayerNode alloc] init];
  [state_->engine attachNode:player];
  [state_->engine connect:player to:state_->mixer format:format()];
  return player;
}

bool AudioEngine::startPlayer(AVAudioPlayerNode* player) const {
  if (!state_->engine.running) return false;
  @try {
    [player play];
    return true;
  } @catch (NSException* exception) {
    // The output has changed since the check, so the engine is about to start again.
    tlr::Logger::warning("Could not start a player: {}", exception.reason.UTF8String);
    return false;
  }
}

}
