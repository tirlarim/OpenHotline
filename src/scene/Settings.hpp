#pragma once
#include <types/types.h>
#include <array>
#include <string>
#include <string_view>

namespace oh {

// A key by its place on the keyboard, so the layout of the language does not matter. The codes come from the
// USB keyboard table, which SDL uses for its scancodes.
struct Key {
  i32 code = 0;
  // Printable ASCII, for the fonts of the game.
  std::string name;

  bool operator==(const Key&) const = default;
};

enum class Control : u8 { Up, Left, Down, Right, Look, Execute, Lock, Restart, Count };
inline constexpr usize controlCount = static_cast<usize>(Control::Count);

// When a gun fires on a touch screen. Its button is a stick that aims.
enum class GunFire : u8 {
  // As the finger leaves the button, so the player aims first: a shot is loud.
  OnRelease,
  // As soon as the finger lands, and for as long as it stays.
  OnTouch,
  // While the finger holds the stick at its rim. Nearer to the middle it only aims.
  AtRim,
  Count
};

struct Settings {
  std::array<Key, controlCount> keys{{{26, "W"}, {4, "A"}, {22, "S"}, {7, "D"}, {225, "Shift"}, {44, "Space"}, {8, "E"}, {21, "R"}}};
  // Percent.
  i32 music = 100;
  i32 sound = 100;
  // The game can be heard while the player uses another app.
  bool backgroundSound = false;
  // A boss repeats his words before the fight after each death, as in the source. With this, noise takes their place.
  bool skipBossTalk = false;
  GunFire gunFire = GunFire::OnRelease;
  // The code of the language. Until the player chooses one, it is empty and the game follows the system.
  std::string language;

  const Key& key(Control control) const { return keys[static_cast<usize>(control)]; }
  // A key that another control uses changes places with the old one, so no control loses its key.
  void bind(Control control, Key key);
  // Keys that open menus cannot be bound.
  static bool bindable(const Key& key);

  bool operator==(const Settings&) const = default;
};

// The name of a key in the current language.
std::string_view keyName(const Key& key);

// Replaces {move}, {look}, {execute}, {lock}, {restart} and {take} with the names of the keys. With a gamepad they are
// the names that an Xbox pad has on its buttons, except {move}, which only the first talk of the tutorial has.
std::string withKeys(std::string_view text, const Settings& settings, bool pad = false);

}
