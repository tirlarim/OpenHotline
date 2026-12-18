#pragma once

#include "WalkSession.hpp"

#include <map>

namespace openhotline {

class WalkRun {
public:
  explicit WalkRun(std::filesystem::path path);
  WalkRun(const WalkRun&) = delete;
  WalkRun& operator=(const WalkRun&) = delete;

  const WalkRoom& room() const { return room_; }
  const WalkSession& player() const { return player_; }

  // Returns true when the renderer needs to load a different room.
  bool step(const WalkInput& input);
  bool leaving() const { return leaving_; }
  float fade() const { return static_cast<float>(fade_) / fadeLimit; }

  void setInvulnerable(bool value) { player_.setInvulnerable(value); }
  void setTrial(WalkSession session);
  void startStairTrial();
  bool startBriefcaseTrial();
  void startTrainTrial();
  void startCarTrial();
  void startAlleyTrial();
  void resetRoom();
  void retry();

private:
  void travel(std::filesystem::path nextPath);

  static constexpr int fadeLimit = 180;
  std::filesystem::path path_;
  WalkRoom room_;
  WalkSession player_;
  WalkSession retry_;
  std::map<std::filesystem::path, WalkRoomState> savedRooms_;
  int fade_ = 0;
  bool leaving_ = false;
  bool multiRoomTrial_ = false;
};

}
