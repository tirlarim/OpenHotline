#pragma once

#include "WalkSession.hpp"
#include "Results.hpp"

#include <map>

namespace openhotline {

class WalkRun {
public:
  explicit WalkRun(std::filesystem::path path, MetroProgress progress = {});
  WalkRun(const WalkRun&) = delete;
  WalkRun& operator=(const WalkRun&) = delete;

  const WalkRoom& room() const { return room_; }
  const WalkSession& player() const { return player_; }
  const std::optional<ResultsScreen>& results() const { return results_; }
  const MetroProgress& progress() const { return progress_; }

  // Returns true when the renderer needs to load a different room or the results screen.
  bool step(const WalkInput& input);
  bool leaving() const { return leaving_; }
  float fade() const { return static_cast<float>(fade_) / fadeLimit; }
  float resultsFade() const { return resultsLeaving_ ? -fade() : fade(); }

  void setInvulnerable(bool value) { player_.setInvulnerable(value); }
  void setTrial(WalkSession session);
  void startStairTrial();
  bool startBriefcaseTrial();
  void startTrainTrial();
  void startCarTrial();
  void startAlleyTrial();
  void startAlleyDepartureTrial();
  void startScoreTrial(bool unlocks = false);
  void startRecordingTrial();
  void resetRoom();
  void retry();

private:
  void travel(std::filesystem::path nextPath);
  void showResults(const std::filesystem::path& path, MissionResults summary, std::optional<MetroProgress> preview = {});
  void stepResults(const WalkInput& input);

  static constexpr int fadeLimit = 180;
  std::filesystem::path path_;
  WalkRoom room_;
  WalkSession player_;
  WalkSession retry_;
  std::map<std::filesystem::path, WalkRoomState> savedRooms_;
  std::optional<ResultsScreen> results_;
  MetroProgress progress_;
  int elapsedSteps_ = 0;
  int retrySteps_ = 0;
  int fade_ = 0;
  bool leaving_ = false;
  bool resultsLeaving_ = false;
  bool multiRoomTrial_ = false;
  bool trial_ = false;
};

}
