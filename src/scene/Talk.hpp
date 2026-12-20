#pragma once
#include "Conversation.hpp"
#include "Interrogation.hpp"
#include "Player.hpp"
#include "PlayerInput.hpp"
#include <types/types.h>
#include <optional>

namespace oh {

// Who speaks to the player now, and what he has heard from the bosses so far.
struct Talk {
  std::optional<Conversation> conversation;
  // The last talk of the biker.
  std::optional<Interrogation> interrogation;
  BossTalks heard;
  // The player does not want to hear the bosses again.
  bool skipsHeard = false;
  // The words on the screen belong to a boss.
  bool bossSpeaks = false;

  // The player can only look around.
  bool talking() const { return interrogation || (conversation && conversation->talking()); }
  // A player with the mask of Phil hears French.
  void say(const Player& player, const Speech& speech);
  // Says nothing if the player has heard it and does not want to hear it again.
  void sayAsBoss(const Player& player, BossTalk talk, const Speech& speech);
  void step(Player& player, const PlayerInput& input);
  // Ends the words of a boss that a checkpoint has kept.
  void cutBoss();
};

}
