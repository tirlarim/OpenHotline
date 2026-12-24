#include "FrontEnd.hpp"
#include "ScreenFade.hpp"
#include <glm/common.hpp>

namespace oh {

FrontEnd::FrontEnd(const FrontEndArt& art, const GameProgress& progress, Settings settings, Start start, bool quits)
    : art_(&art), progress_(progress), settings_(std::move(settings)), quits_(quits), screen_(std::in_place_type<TitleScreen>, TitleChoice::NewGame, quits) {
  if (start == Start::Splash) screen_.emplace<SplashScreen>();
}

std::span<const Sound> FrontEnd::sounds() const {
  if (splash()) return splash()->sounds();
  static constexpr Sound test[]{Sound::Hit};
  return title() && title()->testsSound() ? std::span(test) : std::span<const Sound>{};
}

void FrontEnd::leaveFor(Target target) {
  target_ = target;
  previousFade_ = fade_;
}

std::optional<FrontEndChoice> FrontEnd::step(const MenuInput& input) {
  // The logos have their own fades, and the title comes out of black after them.
  if (auto* splash = std::get_if<SplashScreen>(&screen_)) {
    if (splash->step(input)) screen_.emplace<TitleScreen>(TitleChoice::NewGame, quits_);
    return std::nullopt;
  }
  previousFade_ = fade_;
  const bool leaving = target_ != Target::None;
  fade_ = leaving ? std::min(1.0F, fade_ + 1.0F / 36) : std::max(0.0F, fade_ - 1.0F / 18);
  // A page that fades keeps moving but takes no more orders. It still shows the words for a touch screen or a gamepad.
  const auto orders = leaving ? MenuInput{.touch = input.touch, .pad = input.pad, .view = input.view} : input;

  if (auto* title = std::get_if<TitleScreen>(&screen_)) {
    if (const auto choice = title->step(orders, settings_)) {
      leaveFor(*choice == TitleChoice::NewGame ? Target::NewGame : *choice == TitleChoice::Continue ? Target::Chapters :
               *choice == TitleChoice::Controls ? Target::Controls : Target::Credits);
    }
  } else if (auto* chapters = std::get_if<ChapterScreen>(&screen_)) {
    if (const auto choice = chapters->step(orders)) {
      // The last chapter has no morning, so it opens with its title in both cases.
      const auto& chapter = chapterInfo(static_cast<Chapter>(chapters->chapter()));
      leaveFor(*choice == ChapterScreen::Choice::Back ? Target::Title :
               chapters->intro() && chapter.intro != chapter.mission ? Target::ChapterWithIntro : Target::Chapter);
    }
  } else if (auto* controls = std::get_if<ControlsScreen>(&screen_)) {
    if (controls->step(orders, settings_)) leaveFor(Target::Options);
  } else if (std::get<CreditsScreen>(screen_).step(orders) && !leaving) {
    leaveFor(Target::Quit);
  }
  return leaving && fade_ >= 1 ? arrive() : std::nullopt;
}

std::optional<FrontEndChoice> FrontEnd::arrive() {
  const auto target = std::exchange(target_, Target::None);
  previousFade_ = fade_;
  switch (target) {
    case Target::Title: screen_.emplace<TitleScreen>(TitleChoice::Continue, quits_); break;
    case Target::Options: screen_.emplace<TitleScreen>(TitleChoice::Controls, quits_); break;
    case Target::Controls: screen_.emplace<ControlsScreen>(); break;
    case Target::Chapters: screen_.emplace<ChapterScreen>(progress_); break;
    case Target::Credits: screen_.emplace<CreditsScreen>(art_->credits.bands); break;
    case Target::NewGame: return FrontEndChoice::NewGame;
    case Target::Chapter: return FrontEndChoice::Chapter;
    case Target::ChapterWithIntro: return FrontEndChoice::ChapterWithIntro;
    case Target::Quit: return FrontEndChoice::Quit;
    case Target::None: break;
  }
  return std::nullopt;
}

f32 FrontEnd::volume() const {
  return ends() ? 1 - fade_ : 1;
}

GmxScene FrontEnd::scene(f32 amount, glm::vec2 visible) const {
  GmxScene scene{.camera = sceneCamera(visible), .vignette = viewVignette};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  if (splash()) {
    splash()->append(scene.draws, art_->splash, view, amount);
    return scene;
  }
  if (const auto* shownTitle = title()) shownTitle->append(scene.draws, art_->title, settings_, view, amount);
  if (const auto* shownChapters = chapters()) shownChapters->append(scene.draws, art_->chapters, view, amount);
  if (const auto* shownCredits = credits()) shownCredits->append(scene.draws, art_->credits, view, amount);
  if (const auto* shownControls = controls()) shownControls->append(scene.draws, art_->controls, settings_, view, amount);
  const auto fade = glm::mix(previousFade_, fade_, amount);
  if (fade > 0) scene.draws.push_back(screenFade(target_ == Target::None ? fade : -fade, view));
  return scene;
}

}
