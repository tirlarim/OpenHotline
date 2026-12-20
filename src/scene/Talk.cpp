#include "Talk.hpp"
#include "Mask.hpp"
#include "Texts.hpp"
#include <string>
#include <vector>

namespace oh {
namespace {

// More than twice as long as the cuts of GMX, because it stands for a whole talk.
constexpr i32 rewindSteps = 24;

// Everything that people say during the missions of the first player. The man in the secret sewer speaks no French, and neither
// does the one who chants at the pentagram, because GMX gives his place to the other one.
struct Translation {
  std::vector<std::string> textdata::SpeechesT::*words;
  std::vector<std::string> textdata::FrenchT::*french;
};
constexpr Translation translations[]{
    {&textdata::SpeechesT::alley_hobo, &textdata::FrenchT::alley_hobo},
    {&textdata::SpeechesT::producer_greets, &textdata::FrenchT::producer_greets},
    {&textdata::SpeechesT::producer_pleads, &textdata::FrenchT::producer_pleads},
    {&textdata::SpeechesT::girl_gives_up, &textdata::FrenchT::girl_gives_up},
    {&textdata::SpeechesT::girl_left_behind, &textdata::FrenchT::girl_left_behind},
    {&textdata::SpeechesT::phone_change_of_plans, &textdata::FrenchT::phone_change_of_plans},
    {&textdata::SpeechesT::biker_threatens, &textdata::FrenchT::biker_threatens},
    {&textdata::SpeechesT::biker_despairs, &textdata::FrenchT::biker_despairs},
    {&textdata::SpeechesT::driver_gives_up, &textdata::FrenchT::driver_gives_up},
    {&textdata::SpeechesT::chief_orders, &textdata::FrenchT::chief_orders},
    {&textdata::SpeechesT::prisoner_excuses, &textdata::FrenchT::prisoner_excuses},
    {&textdata::SpeechesT::prisoner_beaten, &textdata::FrenchT::prisoner_beaten},
    {&textdata::SpeechesT::prisoner_shot, &textdata::FrenchT::prisoner_shot},
    {&textdata::SpeechesT::club_owner_denies, &textdata::FrenchT::club_owner_denies},
    {&textdata::SpeechesT::club_owner_pleads, &textdata::FrenchT::club_owner_pleads},
    {&textdata::SpeechesT::boss_greets, &textdata::FrenchT::boss_greets},
    {&textdata::SpeechesT::bodyguard_steps_in, &textdata::FrenchT::bodyguard_steps_in},
    {&textdata::SpeechesT::boss_is_impressed, &textdata::FrenchT::boss_is_impressed},
    {&textdata::SpeechesT::boss_gives_up, &textdata::FrenchT::boss_gives_up},
    {&textdata::SpeechesT::phone_sleepless, &textdata::FrenchT::phone_sleepless},
    {&textdata::SpeechesT::old_man, &textdata::FrenchT::old_man},
    {&textdata::SpeechesT::wiley_asks, &textdata::FrenchT::wiley_asks},
};

Speech inFrench(Speech speech) {
  for (const auto& [words, french] : translations) {
    if (((*texts().speeches).*words).data() == speech.pages.data()) return {(*texts().french).*french, speech.face, speech.frame};
  }
  return speech;
}

}

void Talk::say(const Player& player, const Speech& original) {
  const auto speech = player.masked && player.mask == philMask ? inFrench(original) : original;
  if (conversation) conversation->say(speech);
  else conversation.emplace(speech);
  opens = false;
}

void Talk::sayOpening(const Player& player, Opening opening, const Speech& speech) {
  const auto index = static_cast<usize>(opening);
  if (rewindsHeard && heard.test(index)) rewind = rewindSteps;
  else say(player, speech);
  heard.set(index);
  opens = true;
}

void Talk::step(Player& player, const PlayerInput& input) {
  if (rewind > 0) --rewind;
  if (!conversation) return;
  const bool talked = conversation->talking();
  conversation->step(input.attackPressed || input.executePressed, input.secondaryHeld);
  // objHobo creates a new player, who cannot attack at once. The last click is not a punch.
  if (talked && !conversation->talking()) player.reload = 20;
  if (conversation->finished()) conversation.reset();
}

void Talk::rewindOpening() {
  if (!opens) return;
  conversation.reset();
  rewind = rewindSteps;
}

}
