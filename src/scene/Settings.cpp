#include "Settings.hpp"
#include "Text.hpp"
#include "Texts.hpp"
#include <algorithm>
#include <utility>

namespace oh {

void Settings::bind(Control control, Key key) {
  auto& target = keys[static_cast<usize>(control)];
  const auto other = std::ranges::find(keys, key.code, &Key::code);
  if (other != keys.end()) *other = target;
  target = std::move(key);
}

void Settings::bind(PadAction action, PadInput input) {
  auto& target = buttons[static_cast<usize>(action)];
  if (const auto other = std::ranges::find(buttons, input); other != buttons.end()) *other = target;
  target = input;
}

std::string_view padName(PadInput input) {
  static constexpr std::array<std::string_view, static_cast<usize>(PadInput::Count)> names{"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS", "RS"};
  const auto index = static_cast<usize>(input);
  return index < names.size() ? names[index] : std::string_view{};
}

bool Settings::bindable(const Key& key) {
  // Enter, Escape, Tab, F1 and the Enter key of the number pad.
  constexpr std::array reserved{40, 41, 43, 58, 88};
  return key.code > 0 && !key.name.empty() && !std::ranges::contains(reserved, key.code) &&
         std::ranges::all_of(key.name, [](char letter) { return letter >= ' ' && letter <= '~'; });
}

std::string_view keyName(const Key& key) {
  constexpr i32 space = 44;
  return key.code == space ? std::string_view(texts().controls->space) : key.name;
}

std::string withKeys(std::string_view text, const Settings& settings, bool pad) {
  const auto move = [&] {
    std::string names;
    bool letters = true;
    for (const auto control : {Control::Up, Control::Left, Control::Down, Control::Right}) letters &= keyName(settings.key(control)).size() == 1;
    for (const auto control : {Control::Up, Control::Left, Control::Down, Control::Right}) {
      if (!letters && !names.empty()) names += '/';
      names += keyName(settings.key(control));
    }
    return names;
  };
  auto result = withValue(text, "move", move());
  if (pad) {
    // scrScoreDrawStory names the left shoulder for the look and A for the finish, which the player may bind anew.
    for (const auto& [name, action] : {std::pair("look", PadAction::Look), std::pair("execute", PadAction::Finish), std::pair("lock", PadAction::Lock),
                                       std::pair("take", PadAction::Take)}) {
      result = withValue(result, name, padName(settings.button(action)));
    }
    // After a death checkbutton takes Start or A, which nobody binds anew.
    return withValue(result, "restart", "START");
  }
  for (const auto& [name, control] : {std::pair("look", Control::Look), std::pair("execute", Control::Execute), std::pair("lock", Control::Lock),
                                      std::pair("restart", Control::Restart)}) {
    result = withValue(result, name, keyName(settings.key(control)));
  }
  return withValue(result, "take", texts().hud->right_mouse);
}

}
