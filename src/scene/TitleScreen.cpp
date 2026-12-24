#include "TitleScreen.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "Texts.hpp"
#include <glm/common.hpp>
#include <glm/mat2x2.hpp>
#include <fmt/format.h>
#include <string>

namespace oh {
namespace {

using namespace gm;

// The lines of the menus, in their order.
enum MainLine : usize { NewGame, Continue, Options, Exit };
// Back is the last line. The line of the gun is only there for a touch screen, and the gamepad comes after it.
enum OptionsLine : usize { Controls, Volume, Language, LessTalk, GunFires };
enum VolumeLine : usize { Music, Sounds, Background, VolumeBack };
// The lines of the gamepad are its actions in their order, and then Back.
constexpr usize gamepadBack = padActionCount;

std::string followingLanguage() {
  const auto all = languages();
  const auto current = std::ranges::find(all, language());
  return current == all.end() || current + 1 == all.end() ? all.front() : *(current + 1);
}

const std::string& gunFireName(GunFire fire) {
  const auto& words = *texts().menu;
  switch (fire) {
    case GunFire::OnTouch: return words.on_touch;
    case GunFire::AtRim: return words.at_the_rim;
    case GunFire::OnRelease:
    case GunFire::Count: break;
  }
  return words.on_release;
}

// The next choice in the direction of the step. After the last one comes the first.
GunFire following(GunFire fire, i32 step) {
  constexpr auto count = static_cast<i32>(GunFire::Count);
  return static_cast<GunFire>((static_cast<i32>(fire) + count + step) % count);
}

}

TitleScreen::TitleScreen(TitleChoice selected, bool quits) : quits_(quits) {
  if (selected == TitleChoice::Controls) open(Menu::Options, Controls);
  else open(Menu::Main, static_cast<usize>(selected));
  std::mt19937 random{std::random_device{}()};
  phase_ = std::uniform_real_distribution<f32>(0, 10'000)(random);
}

f32 TitleScreen::tilt(f32 amount) const {
  return -3 * sine(colorPhase(amount) * 3.33F);
}

f32 TitleScreen::colorPhase(f32 amount) const {
  return phase_ + (static_cast<f32>(steps_) + amount - 1) * 0.25F;
}

std::optional<usize> TitleScreen::clickedLine(glm::vec2 click, glm::vec2 view, usize count) const {
  // The whole title is tilted around the middle of the view, so the click turns back by the same angle.
  const auto angle = -tilt(1);
  const glm::mat2 rotation(cosine(angle), -sine(angle), sine(angle), cosine(angle));
  const auto place = view * 0.5F + rotation * click;
  return lineAt(place, firstLine(view), lineSpacing, count, -120, 120);
}

glm::vec2 TitleScreen::firstLine(glm::vec2 view) {
  return {view.x * 0.5F, view.y / 3 - 12 + 66};
}

void TitleScreen::open(Menu menu, usize line) {
  menu_ = menu;
  line_ = line;
}

std::vector<std::string> TitleScreen::labels(Menu menu, const Settings& settings) const {
  const auto& words = *texts().menu;
  switch (menu) {
    case Menu::Main: {
      std::vector<std::string> lines{words.start_game, words.continue_game, words.options};
      if (quits_) lines.push_back(words.exit_game);
      return lines;
    }
    case Menu::Options: {
      std::vector<std::string> lines{words.controls, words.volume, withValue(words.language, "language", texts().language),
                                     withValue(words.less_talk, "state", settings.skipBossTalk ? words.on : words.off)};
      // A mouse fires with its button, so only fingers have this choice.
      if (touch_) lines.push_back(withValue(words.gun_fires, "mode", gunFireName(settings.gunFire)));
      lines.push_back(words.gamepad);
      lines.push_back(words.back);
      return lines;
    }
    case Menu::Volume: return {withValue(words.music, "percent", settings.music), withValue(words.sound, "percent", settings.sound),
                               withValue(words.background_sound, "state", settings.backgroundSound ? words.on : words.off), words.back};
    case Menu::Gamepad: {
      std::vector<std::string> lines;
      for (const auto& [action, text] : {std::pair(PadAction::Attack, &words.pad_attack), std::pair(PadAction::Take, &words.pad_take),
                                         std::pair(PadAction::Finish, &words.pad_finish), std::pair(PadAction::Look, &words.pad_look),
                                         std::pair(PadAction::Lock, &words.pad_lock)}) {
        lines.push_back(withValue(*text, "button", binding_ == action ? std::string_view(words.press_button) : padName(settings.button(action), pad_)));
      }
      lines.push_back(words.back);
      return lines;
    }
  }
  return {};
}

std::optional<TitleChoice> TitleScreen::step(const MenuInput& input, Settings& settings) {
  ++steps_;
  testsSound_ = false;
  palms_.step();
  if (reveal_ < 180) reveal_ += reveal_ < 90 ? 5 : 2;
  touch_ = input.touch;
  pad_ = input.pad.value_or(pad_);
  const auto count = labels(menu_, settings).size();
  line_ = (line_ + count + static_cast<usize>(press_.step(input.direction.y))) % count;
  // A click on a line chooses it. A tap does nothing beside the lines, and a click confirms the chosen line anywhere.
  auto confirms = input.confirm;
  if (input.click) {
    if (const auto hit = clickedLine(*input.click, input.view, count)) {
      line_ = *hit;
      confirms = true;
    }
  }

  const auto side = sidePress_.step(input.direction.x);
  const bool aside = side != 0;

  if (menu_ == Menu::Gamepad) {
    // A pressed button binds the waiting action, also A and B. Without a gamepad, Enter, Escape or a click lets it be.
    if (binding_) {
      if (input.button) settings.bind(*binding_, *input.button);
      if (input.button || input.confirm || input.back || input.click) binding_.reset();
      return std::nullopt;
    }
    if (input.back || (confirms && line_ == gamepadBack)) open(Menu::Options, labels(Menu::Options, settings).size() - 2);
    else if (confirms) binding_ = static_cast<PadAction>(line_);
    return std::nullopt;
  }
  if (menu_ == Menu::Volume) {
    if (input.back || (confirms && line_ == VolumeBack)) {
      open(Menu::Options, Volume);
    } else if (line_ == Background) {
      if (confirms || aside) settings.backgroundSound = !settings.backgroundSound;
    } else if (line_ != VolumeBack && input.direction.x != 0 && steps_ % 2 == 0) {
      // objTitleUpdated changes one percent every second step while the key is down.
      auto& value = line_ == Music ? settings.music : settings.sound;
      const auto changed = std::clamp(value + (input.direction.x > 0 ? 1 : -1), 0, 100);
      testsSound_ = line_ == Sounds && changed != value && changed % 10 == 0;
      value = changed;
    }
    return std::nullopt;
  }
  if (menu_ == Menu::Options) {
    if (input.back || (confirms && line_ == count - 1)) open(Menu::Main, Options);
    else if (confirms && line_ == count - 2) open(Menu::Gamepad, 0);
    else if (line_ == LessTalk && (confirms || aside)) settings.skipBossTalk = !settings.skipBossTalk;
    else if (touch_ && line_ == GunFires && (confirms || aside)) settings.gunFire = following(settings.gunFire, side < 0 ? -1 : 1);
    else if (confirms && line_ == Volume) open(Menu::Volume, Music);
    else if (confirms && line_ == Language) {
      settings.language = followingLanguage();
      settings.startLanguage.clear();
    } else if (confirms && line_ == Controls) return TitleChoice::Controls;
    return std::nullopt;
  }
  // Without the line that leaves, the way back leads nowhere from here.
  if (input.back && quits_) {
    line_ = Exit;
    return TitleChoice::Exit;
  }
  if (!confirms) return std::nullopt;
  if (line_ == Options) {
    open(Menu::Options, Controls);
    return std::nullopt;
  }
  return static_cast<TitleChoice>(line_);
}

void TitleScreen::append(std::vector<SpriteDraw>& draws, const TitleArt& art, const Settings& settings, glm::vec2 view, f32 amount) const {
  const auto dir = colorPhase(amount);
  const auto middle = view * 0.5F;
  const auto first = draws.size();

  const auto sky = glm::mix(black, glm::mix(glm::mix(fuchsia, aqua, 0.5F + 0.5F * cosine(dir * 3.12F)), red, 0.125F - 0.125F * sine(dir * 1.73F)),
                            0.75F - 0.25F * sine(dir * 1.73F));
  draws.push_back(filledRectangle({-20, -20}, view + 20.0F, pack(sky), Gradient{pack(black), false}));
  const auto glow = glm::mix(glm::mix(glm::mix(blue, red, 0.5F + 0.5F * cosine(dir * 3.12F)), yellow, 0.125F - 0.125F * sine(dir * 1.73F)),
                             glm::mix(white, fuchsia, 0.5F + 0.3F * cosine(dir)), 0.5F + 0.5F * cosine(dir * 2.33F));
  palms_.append(draws, art.palms, {middle.x, view.y * 0.7F}, 320, glow, amount);

  std::vector<SpriteDraw> sprites;
  const glm::vec2 center{middle.x, view.y / 3 - 12};
  const auto lines = labels(menu_, settings);
  for (usize index = 0; index < lines.size(); ++index) {
    const auto anchor = firstLine(view) + glm::vec2(0, static_cast<f32>(index) * lineSpacing);
    const auto label = [&](glm::vec2 shift, glm::vec3 color) {
      appendText(sprites, art.menu, lines[index], {.anchor = anchor + shift, .alignment = {0.5F, 0.5F}}, pack(color));
    };
    if (index == line_) {
      const auto length = std::lround(6 + 5 * cosine(dir * 10));
      for (i32 layer = 0; layer < length; ++layer) {
        const auto level = static_cast<f32>(layer);
        label({level, 0}, glm::mix(fuchsia, white, level * 0.085F));
      }
    } else {
      label({1, 1}, glm::mix(white, aqua, 0.5F + 0.5F * cosine(dir * 10)));
      label({0, 0}, glm::mix(white, aqua, 0.5F - 0.5F * cosine(dir * 10)));
    }
  }

  const auto logo = [&](usize frame, glm::vec2 offset, glm::vec3 color) {
    auto pose = art.logo.at(frame);
    pose.position = center + offset;
    pose.rotation = -5 * sine(dir * 4);
    pose.color = pack(color);
    sprites.push_back(std::move(pose));
  };
  if (reveal_ > 90) {
    const auto back = glm::mix(fuchsia, aqua, std::abs(cosine(reveal_)));
    const auto letters = std::max(1.0F, 40 * cosine(dir * 12));
    const auto layers = std::lround(1 + (reveal_ - 90) * 0.4F);
    for (i32 layer = 0; layer < layers; ++layer) {
      const auto level = static_cast<f32>(layer);
      const auto offset = level * 0.25F * glm::vec2(cosine(dir * 4), -sine(dir * 4));
      logo(0, offset, glm::mix(fuchsia, back, level * 0.025F));
      if (level < letters) logo(1, offset, glm::mix(red, white, level * 0.025F));
    }
  } else {
    logo(0, {0, 0}, fuchsia);
  }
  appendOutlined(draws, std::move(sprites));

  // GMX has black bars above and below the menu. The port fills the whole screen; only the chapters keep them.
  turn(std::span(draws).subspan(first), middle, tilt(amount));
}

}
