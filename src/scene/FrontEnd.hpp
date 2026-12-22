#pragma once
#include "ChapterScreen.hpp"
#include "ControlsScreen.hpp"
#include "CreditsScreen.hpp"
#include "Results.hpp"
#include "Sound.hpp"
#include "SplashScreen.hpp"
#include "TitleScreen.hpp"
#include <types/types.h>
#include <optional>
#include <variant>

namespace oh {

struct FrontEndArt {
  TitleArt title;
  ChapterArt chapters;
  CreditsArt credits;
  ControlsArt controls;
  SplashArt splash;
};

FrontEndArt loadFrontEndArt(const std::filesystem::path& directory);

enum class FrontEndChoice { NewGame, Chapter, ChapterWithIntro, Quit };

// Everything before and after the game: the logos, the title, the list of chapters and the credits at the exit.
class FrontEnd {
public:
  enum class Start { Title, Splash };

  // The art must outlive the front end. The program may end itself where quits is true, so the title has a line for it.
  // iPadOS has no such thing: the player leaves through the home screen, and the system ends the game later.
  FrontEnd(const FrontEndArt& art, const GameProgress& progress, Settings settings = {}, Start start = Start::Title, bool quits = true);

  // Returns the choice in the step in which the picture has faded out.
  std::optional<FrontEndChoice> step(const MenuInput& input);
  // An amount below 1 draws the motion between the previous step and this one.
  // Gets everything that the window shows. See sceneCamera.
  GmxScene scene(f32 amount, glm::vec2 visible) const;
  // The music fades out with the picture, except between two pages.
  f32 volume() const;
  // The options change them at once.
  const Settings& settings() const { return settings_; }
  // The player hears the logos and the new volume.
  std::span<const Sound> sounds() const;

  const SplashScreen* splash() const { return std::get_if<SplashScreen>(&screen_); }
  const TitleScreen* title() const { return std::get_if<TitleScreen>(&screen_); }
  const ChapterScreen* chapters() const { return std::get_if<ChapterScreen>(&screen_); }
  // The chapter that the player has chosen in the list.
  Chapter chapter() const { return chapters() ? static_cast<Chapter>(chapters()->chapter()) : Chapter::Metro; }
  const CreditsScreen* credits() const { return std::get_if<CreditsScreen>(&screen_); }
  const ControlsScreen* controls() const { return std::get_if<ControlsScreen>(&screen_); }

private:
  enum class Target { None, Title, Options, Chapters, Credits, Controls, NewGame, Chapter, ChapterWithIntro, Quit };

  void leaveFor(Target target);
  // Opens the next page or returns the choice that ends the front end.
  std::optional<FrontEndChoice> arrive();
  bool ends() const { return target_ >= Target::NewGame; }

  const FrontEndArt* art_;
  GameProgress progress_;
  Settings settings_;
  bool quits_;
  std::variant<TitleScreen, ChapterScreen, CreditsScreen, ControlsScreen, SplashScreen> screen_;
  Target target_ = Target::None;
  // From 1 for black to 0 for a clear picture.
  f32 fade_ = 1;
  f32 previousFade_ = 1;
};

}
