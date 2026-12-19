#include "Settings.hpp"

#include <algorithm>

namespace openhotline {

void Settings::bind(Control control, Key key) {
  auto& target = keys[static_cast<usize>(control)];
  const auto other = std::ranges::find(keys, key.code, &Key::code);
  if (other != keys.end()) *other = target;
  target = std::move(key);
}

bool Settings::bindable(const Key& key) {
  // Enter, Escape, Tab, F1 and the Enter key of the number pad.
  constexpr std::array reserved{40, 41, 43, 58, 88};
  return key.code > 0 && !key.name.empty() && !std::ranges::contains(reserved, key.code) &&
         std::ranges::all_of(key.name, [](char letter) { return letter >= ' ' && letter <= '~'; });
}

std::string withKeys(std::string_view text, const Settings& settings) {
  const auto move = [&] {
    std::string names;
    bool letters = true;
    for (const auto control : {Control::Up, Control::Left, Control::Down, Control::Right}) letters &= settings.key(control).name.size() == 1;
    for (const auto control : {Control::Up, Control::Left, Control::Down, Control::Right}) {
      if (!letters && !names.empty()) names += '/';
      names += settings.key(control).name;
    }
    return names;
  };
  std::string result(text);
  const auto replace = [&](std::string_view token, const std::string& name) {
    for (auto at = result.find(token); at != result.npos; at = result.find(token, at + name.size())) result.replace(at, token.size(), name);
  };
  replace("{move}", move());
  replace("{look}", settings.key(Control::Look).name);
  replace("{execute}", settings.key(Control::Execute).name);
  replace("{lock}", settings.key(Control::Lock).name);
  replace("{restart}", settings.key(Control::Restart).name);
  return result;
}

}
