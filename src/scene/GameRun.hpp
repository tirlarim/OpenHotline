#pragma once
#include "RoomSession.hpp"
#include "ChapterTitle.hpp"
#include "CityDrive.hpp"
#include "EndCredits.hpp"
#include "LastRide.hpp"
#include "PartTitle.hpp"
#include "Results.hpp"
#include "Rewind.hpp"
#include "WalkHome.hpp"
#include <types/types.h>
#include <concepts>
#include <map>
#include <optional>
#include <random>
#include <utility>
#include <variant>

namespace oh {

class GameRun {
public:
  // With a seed, each room gets other weapons and enemies every time. Without one a run always plays out the same way.
  explicit GameRun(std::filesystem::path path, GameProgress progress = {}, std::optional<u32> seed = {});
  GameRun(const GameRun&) = delete;
  GameRun& operator=(const GameRun&) = delete;

  const Room& room() const { return room_; }
  const RoomSession& player() const { return player_; }
  // The player session to draw between the last two steps. The optional cursor position updates the aim at once.
  RoomSession view(f32 amount, std::optional<glm::vec2> look = {}) const;
  // The scene that fills the view, or nothing if it is another one or the room. The next step may end it.
  std::optional<const ResultsScreen&> results() const { return shown<ResultsScreen>(); }
  std::optional<const PartTitle&> partTitle() const { return shown<PartTitle>(); }
  std::optional<const ChapterTitle&> chapterTitle() const { return shown<ChapterTitle>(); }
  std::optional<const CityDrive&> drive() const { return shown<CityDrive>(); }
  std::optional<const WalkHome&> walkHome() const { return shown<WalkHome>(); }
  std::optional<const EndCredits&> credits() const { return shown<EndCredits>(); }
  std::optional<const Rewind&> rewind() const { return shown<Rewind>(); }
  std::optional<const LastRide&> lastRide() const { return shown<LastRide>(); }
  // The player does not want to see all names, after his own story or after the one of the biker.
  void leaveCredits();
  // The letters of the secret sentence are in their places. The computer of the janitors asks for it.
  void solvePuzzle();
  // The results, the titles, the drive home and the credits fill the view instead of the room.
  bool showsScene() const { return !std::holds_alternative<std::monostate>(screen_); }
  // The picture of that scene. The room has none here.
  GmxScene scene(f32 amount, glm::vec2 visible) const;
  const GameProgress& progress() const { return progress_; }
  // The mission time. Menus and conversations do not count.
  i32 elapsedSteps() const { return elapsedSteps_; }

  // Returns true when the renderer needs to load a different room or the results screen.
  bool step(const PlayerInput& input);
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
  void setTrial(RoomSession session);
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
  friend class Trials;

  // What fills the view instead of the room.
  using Screen = std::variant<std::monostate, ResultsScreen, PartTitle, ChapterTitle, CityDrive, WalkHome, EndCredits, Rewind, LastRide>;

  // A variant can be made in place only from one of its own types.
  template <typename Wanted>
    requires std::constructible_from<Screen, std::in_place_type_t<Wanted>, const Wanted&>
  std::optional<const Wanted&> shown() const {
    const auto* const screen = std::get_if<Wanted>(&screen_);
    return screen ? std::optional<const Wanted&>(*screen) : std::nullopt;
  }

  // Steps the scene or the room. Returns the same as step.
  bool advance(const PlayerInput& input);
  bool stepRoom(const PlayerInput& input);
  std::optional<Music> roomMusic() const;
  f32 roomMusicVolume() const;
  void beginMission();
  void showTitle();
  // Gives the player the mask of the profile and removes a letter that was found before.
  void applyProgress(RoomSession& session) const;
  // Drops the previous step after a cut, so nothing blends across it.
  void cutView();
  void travel(std::filesystem::path nextPath);
  void showResults(const std::filesystem::path& path, MissionResults summary, std::optional<GameProgress> preview = {});
  // Returns true when the results end and the store opens.
  bool stepResults(ResultsScreen& results, const PlayerInput& input);
  void closeScenes();
  // The story is over.
  void showCredits();
  // Goes on from the tutorial to the first dream, and from a dream to the apartment.
  void endStory();
  // Remembers this moment for the next try.
  void saveCheckpoint();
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
  Room room_;
  RoomSession player_;
  RoomSession retry_;
  std::map<std::filesystem::path, RoomState> savedRooms_;
  // The scene that fills the view instead of the room.
  Screen screen_;
  // How the murderer has left the player.
  std::optional<Fallen> fallen_;
  GameProgress progress_;
  Settings settings_;
  // The gamepad that plays, for the words of the results.
  std::optional<PadBrand> pad_;
  // A chapter that starts with its title forgets them.
  Openings heardOpenings_;
  i32 elapsedSteps_ = 0;
  i32 retrySteps_ = 0;
  // Masks from the mission that the results have not shown yet.
  std::vector<i32> foundMasks_;
  std::optional<RoomSession> previous_;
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
