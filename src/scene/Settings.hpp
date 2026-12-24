#pragma once
#include <types/types.h>
#include <array>
#include <optional>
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

// The buttons and the triggers of a gamepad that an action can have, by their place: South is A on an Xbox pad.
enum class PadInput : u8 { South, East, West, North, LeftShoulder, RightShoulder, LeftTrigger, RightTrigger, LeftStick, RightStick, Count };
// What the gamepad does in a fight with the buttons that the player chooses. Start, the pad and the sticks stay as they
// are, and so do A and B in the menus.
enum class PadAction : u8 { Attack, Take, Finish, Look, Lock, Count };
inline constexpr usize padActionCount = static_cast<usize>(PadAction::Count);

// Whose names the buttons of a gamepad have. An unknown one has those of Xbox.
enum class PadBrand : u8 { Xbox, PlayStation, Nintendo, Count };
// The name on that button, the same in every language. The fonts have no pictures of the four shapes of PlayStation.
std::string_view padName(PadInput input, PadBrand brand = PadBrand::Xbox);
std::string_view padStartName(PadBrand brand);
// The button that confirms in the menus and goes on in talks. A is at the right on a pad of Nintendo, and its players
// confirm with it. The other one of the two goes back.
constexpr PadInput padConfirm(PadBrand brand) { return brand == PadBrand::Nintendo ? PadInput::East : PadInput::South; }
// The button that begins the mission again on the last page of the results.
inline constexpr PadInput padReplay = PadInput::West;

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
  // scrXboxPlayerMouse: the right trigger attacks, the left one takes and throws, A finishes, the left shoulder looks
  // further and a click of the right stick locks on. The right shoulder, which also takes there, stays free here.
  std::array<PadInput, padActionCount> buttons{{PadInput::RightTrigger, PadInput::LeftTrigger, PadInput::South, PadInput::LeftShoulder, PadInput::RightStick}};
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
  // From the command line, for this start only: it comes before the language above, and nobody saves it. A choice of the
  // player in the options ends it.
  std::string startLanguage;

  const Key& key(Control control) const { return keys[static_cast<usize>(control)]; }
  // A key that another control uses changes places with the old one, so no control loses its key.
  void bind(Control control, Key key);
  PadInput button(PadAction action) const { return buttons[static_cast<usize>(action)]; }
  // The same for the buttons of a gamepad.
  void bind(PadAction action, PadInput input);
  // Keys that open menus cannot be bound.
  static bool bindable(const Key& key);

  bool operator==(const Settings&) const = default;
};

// The name of a key in the current language.
std::string_view keyName(const Key& key);

// Replaces {move}, {look}, {execute}, {lock}, {restart} and {take} with the names of the keys. With a gamepad they are
// the names of its buttons, and so are {attack}, {confirm}, {replay} and {pause}, but {move} stays the names of the keys.
std::string withKeys(std::string_view text, const Settings& settings, std::optional<PadBrand> pad = {});

}
