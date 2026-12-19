#pragma once

#include "ChapterScreen.hpp"
#include "CreditsScreen.hpp"
#include "Results.hpp"
#include "TitleScreen.hpp"

#include <types/types.h>

#include <optional>
#include <variant>

namespace openhotline {

struct FrontEndArt {
  TitleArt title;
  ChapterArt chapters;
  CreditsArt credits;
};

FrontEndArt loadFrontEndArt(const std::filesystem::path& directory);

enum class FrontEndChoice { NewGame, Chapter, ChapterWithIntro, Quit };

// Everything before and after the game: the title, the list of chapters and the credits at the exit.
class FrontEnd {
public:
  // The art must outlive the front end.
  FrontEnd(const FrontEndArt& art, const MetroProgress& progress);

  // Returns the choice in the step in which the picture has faded out.
  std::optional<FrontEndChoice> step(const MenuInput& input);
  // An amount below 1 draws the motion between the previous step and this one.
  // A width above the GMX view extends the scene to the sides of a wide window.
  GmxScene scene(f32 amount, f32 visibleWidth) const;
  // The music fades out with the picture, except between two pages.
  f32 volume() const;

  const TitleScreen* title() const { return std::get_if<TitleScreen>(&screen_); }
  const ChapterScreen* chapters() const { return std::get_if<ChapterScreen>(&screen_); }
  const CreditsScreen* credits() const { return std::get_if<CreditsScreen>(&screen_); }

private:
  enum class Target { None, Title, Chapters, Credits, NewGame, Chapter, ChapterWithIntro, Quit };

  void leaveFor(Target target);
  // Opens the next page or returns the choice that ends the front end.
  std::optional<FrontEndChoice> arrive();
  bool ends() const { return target_ >= Target::NewGame; }

  const FrontEndArt* art_;
  MetroProgress progress_;
  std::variant<TitleScreen, ChapterScreen, CreditsScreen> screen_;
  Target target_ = Target::None;
  // From 1 for black to 0 for a clear picture.
  f32 fade_ = 1;
  f32 previousFade_ = 1;
};

}
