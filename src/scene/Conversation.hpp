#pragma once
#include "Hud.hpp"
#include <types/types.h>
#include <glm/vec3.hpp>
#include <bitset>
#include <optional>
#include <span>
#include <string>

namespace oh {

enum class Face : u8 { Hobo, Dream, Phone, Letter, Clerk, Form, Cook, Cutting, VideoClerk, Producer, ProducerHurt, Girl, Barkeeper, Crocodile, Dennis, Jonatan, Biker, BikerHurt, BikerDying, Assassin, DogOwner, DeadDog, KitchenCorpse, DeadDrinker, Driver, RatMask, DeadGirl, Doctor, Police, Chief, Prisoner, PrisonerHurt, Files, ClubOwner, ClubOwnerScared, Boss, BossMad, Bodyguard, OldMan, BarKeeper, HideoutMan, Executive, SternDennis, SternJonatan, Brandon, Wiley, Count };

// What somebody says. Each page is on the screen at once and can have several lines. The pages must outlive the conversation.
struct Speech {
  std::span<const std::string> pages;
  Face face = Face::Hobo;
  // Without a frame the face moves.
  std::optional<usize> frame;
  // As many pages for a player with a gamepad, if the ones above name keys.
  std::span<const std::string> gamepadPages;
};

// What the bosses say before their fights. It lies behind the checkpoint, so the player comes to it again after each death.
// What they say between two fights and after the last one is not here: it lets the player breathe, so it always stays.
enum class Opening : u8 { Hobo, Producer, Biker, Chief, Boss, Intruder, Count };
using Openings = std::bitset<static_cast<usize>(Opening::Count)>;

// A talking head that slides in from the right, with its words below. The game waits until the player has read them.
class Conversation {
public:
  explicit Conversation(const Speech& speech) { say(speech); }

  // Goes on with other words. The picture stays where it is. Without pages there is nothing to wait for.
  void say(const Speech& speech);

  // A press turns the page. Holding the skip button for half a second ends the conversation.
  void step(bool advance, bool skip);
  bool talking() const { return talking_; }
  // The picture has left the view as well.
  bool finished() const { return !talking_ && panel_ <= 0; }
  usize page() const { return page_; }
  std::span<const std::string> words() const { return speech_.pages; }
  // The page on the screen, in the words for a gamepad while one plays.
  const std::string& shownPage(std::optional<PadBrand> pad) const;

  // A spotlight can replace the colors of the panel.
  void append(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, const Settings& settings,
              std::optional<glm::vec3> light = {}, std::optional<PadBrand> pad = {}) const;
  // The colored panel with the talking head, between the black bars.
  struct Panel {
    f32 width = 0;
    f32 bars = 0;
    Face face = Face::Hobo;
    usize frame = 0;
    f32 phase = 0;
    std::optional<glm::vec3> light = {};
  };
  static void appendPanel(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, const Panel& panel);
  // One page of words. Hidden goes from 1 for black to 0 for their own colors.
  static void appendWords(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, std::string_view page, const Settings& settings, f32 phase, f32 hidden,
                          std::optional<PadBrand> pad = {});
  // Only the black bars at the top and at the bottom.
  static void appendBars(std::vector<SpriteDraw>& draws, glm::vec2 view, f32 height);
  f32 bars() const { return bars_; }
  // The height of the bars when nobody talks.
  static constexpr f32 closedBars = 15;

private:
  Speech speech_;
  usize page_ = 0;
  bool talking_ = true;
  // Steps until the next press counts. The text fades in meanwhile.
  i32 reload_ = 10;
  i32 skipSteps_ = 0;
  i32 steps_ = 0;
  // The height of the top bar and the width of the colored panel.
  f32 bars_ = 15;
  f32 panel_ = 0;
};

}
