#pragma once
#include "Conversation.hpp"
#include "Interrogation.hpp"
#include "Player.hpp"
#include "PlayerInput.hpp"
#include <types/types.h>
#include <optional>

namespace oh {

// Who speaks to the player now, and which bosses have already spoken to him.
struct Talk {
  std::optional<Conversation> conversation;
  // The last talk of the biker.
  std::optional<Interrogation> interrogation;
  Openings heard;
  // The player wants to hear every opening only once. After that, noise takes its place like the pieces of time that he
  // forgets in the story.
  bool rewindsHeard = false;
  // The last words are an opening.
  bool opens = false;
  // Steps until the rewound words are over. The scenes wait for them as for spoken ones.
  i32 rewind = 0;

  bool rewinding() const { return rewind > 0; }
  // The player can only look around.
  bool talking() const { return rewinding() || interrogation || (conversation && conversation->talking()); }
  // A player with the mask of Phil hears French.
  void say(const Player& player, const Speech& speech);
  void sayOpening(const Player& player, Opening opening, const Speech& speech);
  void step(Player& player, const PlayerInput& input);
  // For a checkpoint in the middle of an opening.
  void rewindOpening();
};

}
