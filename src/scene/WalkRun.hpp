#pragma once

#include "WalkSession.hpp"
#include "ChapterTitle.hpp"
#include "CityDrive.hpp"
#include "EndCredits.hpp"
#include "LastRide.hpp"
#include "PartTitle.hpp"
#include "Results.hpp"
#include "Rewind.hpp"
#include "WalkHome.hpp"

#include <types/types.h>

#include <map>
#include <random>

namespace oh {

class WalkRun {
public:
  // With a seed, each room gets other weapons and enemies every time. Without one a run always plays out the same way.
  explicit WalkRun(std::filesystem::path path, GameProgress progress = {}, std::optional<u32> seed = {});
  WalkRun(const WalkRun&) = delete;
  WalkRun& operator=(const WalkRun&) = delete;

  const WalkRoom& room() const { return room_; }
  const WalkSession& player() const { return player_; }
  // The player session to draw between the last two steps. The optional cursor position updates the aim at once.
  WalkSession view(f32 amount, std::optional<glm::vec2> look = {}) const;
  const std::optional<ResultsScreen>& results() const { return results_; }
  const std::optional<PartTitle>& partTitle() const { return partTitle_; }
  const std::optional<ChapterTitle>& chapterTitle() const { return chapterTitle_; }
  const std::optional<CityDrive>& drive() const { return drive_; }
  const std::optional<WalkHome>& walkHome() const { return walkHome_; }
  const std::optional<EndCredits>& credits() const { return credits_; }
  const std::optional<Rewind>& rewind() const { return rewind_; }
  const std::optional<LastRide>& lastRide() const { return lastRide_; }
  // The player does not want to see all names, after his own story or after the one of the biker.
  void leaveCredits();
  // The letters of the secret sentence are in their places. The computer of the janitors asks for it.
  void solvePuzzle();
  // The results, the titles, the drive home and the credits fill the view instead of the room.
  bool showsScene() const { return results_ || partTitle_ || chapterTitle_ || drive_ || walkHome_ || credits_ || rewind_ || lastRide_; }
  GmxScene scene(f32 amount, f32 visibleWidth) const;
  const GameProgress& progress() const { return progress_; }
  // The mission time. Menus and conversations do not count.
  i32 elapsedSteps() const { return elapsedSteps_; }

  // Returns true when the renderer needs to load a different room or the results screen.
  bool step(const WalkInput& input);
  // Results of a trial are a preview. They never reach the saved profile.
  bool trial() const { return trial_; }
  // What the last step made audible.
  std::span<const Sound> sounds() const;
  // The track for this point of the mission. It follows from the state, so a retry needs no extra care.
  std::optional<Music> music() const;
  // Fades to zero before the track changes with a room or the last page of the results.
  f32 musicVolume() const;
  // The sound of the noise lasts longer than its picture.
  bool noisy() const { return !showsScene() && player_.noisy(); }
  // The alarm of a metal detector ends before its sound does.
  bool ringing() const { return !showsScene() && player_.ringing(); }
  // The siren of the police goes on until the player drives away.
  f32 sirenVolume() const;
  // The last chapter of this port has ended, with the drive home or with the credits.
  bool finished() const { return finished_; }
  bool leaving() const { return leaving_; }
  f32 fade(f32 amount = 1) const;
  // The same fades with a negative sign while the room or the page leaves.
  f32 roomFade(f32 amount = 1) const;
  f32 resultsFade(f32 amount = 1) const;

  // The names of the keys in the hints follow the settings.
  void setSettings(const Settings& settings) { settings_ = settings; }
  void setInvulnerable(bool value) { player_.setInvulnerable(value); }
  void setTrial(WalkSession session);
  // Lets the player choose a mask now and on every new start of the mission from the station.
  void startWithMaskMenu();
  // Switches to another mission. The path names its first room.
  void startMission(std::filesystem::path path);
  // Shows the title of the chapter and then starts its mission.
  void startChapter(Chapter chapter);
  // Starts the story before a chapter, without the title of its part.
  void startStory(Chapter chapter);
  // Starts the mission again from its first room and forgets everything since then.
  void restartMission();
  void resetRoom();
  // Returns to the last checkpoint. A mission with saved results restarts from its first room instead,
  // so one run cannot add to the career score twice.
  void retry();

private:
  friend class WalkTrials;

  bool advance(const WalkInput& input);
  void beginMission();
  void showTitle();
  // Gives the player the mask of the profile and removes a letter that was found before.
  void applyProgress(WalkSession& session) const;
  // Drops the previous step after a cut, so nothing blends across it.
  void cutView();
  void travel(std::filesystem::path nextPath);
  void showResults(const std::filesystem::path& path, MissionResults summary, std::optional<GameProgress> preview = {});
  // Returns true when the results end and the store opens.
  bool stepResults(const WalkInput& input);
  void closeScenes();
  // The story is over.
  void showCredits();
  // Goes on from the tutorial to the first dream, and from a dream to the apartment.
  void endStory();
  // Goes back to the last moment that the game remembers, as after a death.
  void sendBack();
  void returnToCheckpoint();
  // The player leaves the hospital, which is the end of his chapter.
  void leaveHospital();
  // Shows the title of the part if the chapter opens one, and then its first room.
  // The mission counts no points, so the next chapter follows at once.
  bool leaveWithoutResults();
  // The biker rides away, which is the end of his story.
  bool startLastRide();
  // Shows the masks that the player has found since then.
  bool endLastRide();
  // Returns false after the last chapter that is ported, after the end of the story, and after a bonus chapter.
  bool openNextChapter();
  void openChapter(Chapter chapter);
  void enterMission(RoomId room);
  // The player has left nobody alive on this other floor.
  bool clearBefore(RoomId floor) const;
  // For a mission that ends when all of its floors are clear.
  bool floorsClear() const;

  u32 nextSeed();

  static constexpr i32 fadeLimit = 180;
  std::optional<std::mt19937> luck_;
  std::filesystem::path missionPath_;
  std::filesystem::path path_;
  WalkRoom room_;
  WalkSession player_;
  WalkSession retry_;
  std::map<std::filesystem::path, WalkRoomState> savedRooms_;
  std::optional<ResultsScreen> results_;
  std::optional<PartTitle> partTitle_;
  std::optional<ChapterTitle> chapterTitle_;
  std::optional<CityDrive> drive_;
  std::optional<WalkHome> walkHome_;
  // How the murderer has left the player.
  std::optional<Fallen> fallen_;
  std::optional<EndCredits> credits_;
  std::optional<Rewind> rewind_;
  std::optional<LastRide> lastRide_;
  GameProgress progress_;
  Settings settings_;
  // A chapter that starts with its title forgets them.
  BossTalks heardTalks_;
  i32 elapsedSteps_ = 0;
  i32 retrySteps_ = 0;
  // Masks from the mission that the results have not shown yet.
  std::vector<i32> foundMasks_;
  std::optional<WalkSession> previous_;
  i32 fade_ = 0;
  i32 previousFade_ = 0;
  bool previousResultsLeaving_ = false;
  bool leaving_ = false;
  bool resultsLeaving_ = false;
  bool multiRoomTrial_ = false;
  bool trial_ = false;
  bool finished_ = false;
  bool maskMenu_ = false;
};

}
