#pragma once

#include "WalkSession.hpp"
#include "Results.hpp"

#include <types/types.h>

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
  // Results of a trial are a preview. They never reach the saved profile.
  bool trial() const { return trial_; }
  bool leaving() const { return leaving_; }
  f32 fade() const { return static_cast<f32>(fade_) / fadeLimit; }
  f32 resultsFade() const { return resultsLeaving_ ? -fade() : fade(); }

  void setInvulnerable(bool value) { player_.setInvulnerable(value); }
  void setTrial(WalkSession session);
  void resetRoom();
  // Returns to the last checkpoint. A mission with saved results restarts from its first room instead,
  // so one run cannot add to the career score twice.
  void retry();

private:
  friend class WalkTrials;

  void restartMission();
  void travel(std::filesystem::path nextPath);
  void showResults(const std::filesystem::path& path, MissionResults summary, std::optional<MetroProgress> preview = {});
  void stepResults(const WalkInput& input);

  static constexpr i32 fadeLimit = 180;
  std::filesystem::path missionPath_;
  std::filesystem::path path_;
  WalkRoom room_;
  WalkSession player_;
  WalkSession retry_;
  std::map<std::filesystem::path, WalkRoomState> savedRooms_;
  std::optional<ResultsScreen> results_;
  MetroProgress progress_;
  i32 elapsedSteps_ = 0;
  i32 retrySteps_ = 0;
  i32 fade_ = 0;
  bool leaving_ = false;
  bool resultsLeaving_ = false;
  bool multiRoomTrial_ = false;
  bool trial_ = false;
};

}
