#include "Interrogation.hpp"

#include "Palette.hpp"
#include "Texts.hpp"
#include "errors/RuntimeError.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <utility>

namespace oh {
namespace {

using namespace gm;

constexpr i32 pageDelay = 10;
constexpr i32 skipDelay = 30;
constexpr f32 openBars = 45;
constexpr f32 openPanel = 180;
// The two lines, from the lower edge of the view.
constexpr f32 firstLine = 58.5F;
constexpr f32 lineDistance = 18;

constexpr auto dennis = Face::Dennis;
constexpr auto jonatan = Face::Jonatan;
constexpr auto biker = Face::Biker;
constexpr auto sternDennis = Face::SternDennis;
constexpr auto sternJonatan = Face::SternJonatan;

struct Answer {
  std::vector<std::string> textdata::SpeechesT::*pages;
  std::span<const Face> faces;
};

// Who says each page, in the order of the questions.
constexpr std::array downHere{jonatan, dennis, jonatan};
constexpr std::array whoAreYou{dennis, jonatan, dennis, jonatan};
constexpr std::array workingFor{dennis, jonatan, dennis};
constexpr std::array phoneGuys{jonatan, dennis, jonatan};
constexpr std::array aGame{jonatan, dennis, jonatan};
constexpr std::array whyDoThis{dennis, jonatan, jonatan, dennis};
constexpr std::array whyKill{dennis, jonatan, dennis};
constexpr std::array pointless{jonatan, dennis, dennis};
constexpr std::array thatsIt{dennis, jonatan, jonatan, dennis};
constexpr std::array lastWords{dennis, jonatan};
constexpr std::array confession{
    biker, biker, jonatan, dennis, biker, biker, biker, dennis, jonatan, biker,
    sternDennis, biker, biker, biker, biker, sternDennis, sternJonatan, sternJonatan, sternDennis, biker,
    sternDennis, sternJonatan, sternJonatan, sternDennis, biker, sternJonatan, sternDennis, sternDennis, sternDennis, sternJonatan,
    biker, biker, sternJonatan, sternDennis, sternDennis, sternJonatan, sternDennis, biker, biker, biker};

using Words = textdata::SpeechesT;
// The source forgets to count the pages of the third answer. After a long answer before it, an old page came back at its end.
constexpr std::array answers{
    Answer{&Words::answer_down_here, downHere}, Answer{&Words::answer_who_are_you, whoAreYou},
    Answer{&Words::answer_working_for, workingFor}, Answer{&Words::answer_phone_guys, phoneGuys},
    Answer{&Words::answer_a_game, aGame}, Answer{&Words::answer_why_do_this, whyDoThis},
    Answer{&Words::answer_why_kill, whyKill}, Answer{&Words::answer_pointless, pointless},
    Answer{&Words::answer_thats_it, thatsIt}, Answer{&Words::answer_last_words, lastWords}};

}

Interrogation::Interrogation(bool files) : files_(files) {
  if (!files) return;
  pages_ = texts().speeches->janitors_confess;
  faces_ = confession;
  if (pages_.size() != faces_.size()) throw RuntimeError("The janitors confess {} pages instead of {}", pages_.size(), faces_.size());
}

void Interrogation::show(Face face) {
  if (face != face_) nextFace_ = face;
}

void Interrogation::ask() {
  pages_ = {};
  faces_ = {};
  selected_ = 0;
  show(Face::Biker);
}

void Interrogation::pick(usize question) {
  const auto& answer = answers.at(round_ * 2 + question);
  pages_ = (*texts().speeches).*answer.pages;
  faces_ = answer.faces;
  if (pages_.size() != faces_.size()) throw RuntimeError("An answer of the janitors has {} pages instead of {}", pages_.size(), faces_.size());
  page_ = 0;
  show(faces_.front());
}

void Interrogation::endSpeech() {
  if (files_ || ++round_ == rounds) closing_ = true;
  else ask();
}

void Interrogation::turnPage() {
  if (page_ + 1 == pages_.size()) {
    endSpeech();
    return;
  }
  ++page_;
  show(faces_[page_]);
}

std::optional<usize> Interrogation::lineUnder(const Input& input) {
  if (!input.pointer) return std::nullopt;
  const auto down = input.pointer->y - input.view.y * 0.5F + firstLine;
  if (down <= 0 || down >= 2 * lineDistance) return std::nullopt;
  return down < lineDistance ? 0 : 1;
}

void Interrogation::step(const Input& input) {
  ++steps_;
  if (closing_) {
    bars_ = std::max(Conversation::closedBars, bars_ - 2.5F);
    panel_ = std::max(0.0F, panel_ - 10);
    return;
  }
  bars_ = std::min(openBars, bars_ + 2.5F);
  const auto direction = input.vertical > 0 ? 1 : input.vertical < 0 ? -1 : 0;
  const bool moved = direction != 0 && direction_ && *direction_ != direction;
  direction_ = direction;
  const bool pointed = input.pointer != pointer_;
  pointer_ = input.pointer;
  skipSteps_ = input.skip ? skipSteps_ + 1 : 0;
  if (nextFace_) {
    // Nobody can read a page while the panel is away, so no press turns it. In the source it did.
    panel_ = std::max(0.0F, panel_ - 10);
    if (panel_ <= 0) face_ = *std::exchange(nextFace_, std::nullopt);
    return;
  }
  panel_ = std::min(openPanel, panel_ + 10);
  const auto line = lineUnder(input);
  if (asks()) {
    if (moved) selected_ = direction > 0 ? 1 : 0;
    if (line && (pointed || input.click)) selected_ = *line;
  }
  if (reload_ > 0) {
    --reload_;
    return;
  }
  if (asks()) {
    if (!input.confirm && !(input.click && line)) return;
    pick(selected_);
  } else if (skipSteps_ > skipDelay) {
    skipSteps_ = 0;
    endSpeech();
  } else if (input.click || input.confirm) {
    turnPage();
  } else {
    return;
  }
  reload_ = pageDelay;
}

void Interrogation::append(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, const Settings& settings) const {
  const auto phase = static_cast<f32>(steps_);
  Conversation::appendPanel(draws, art, view, {.width = panel_, .bars = bars_, .face = face_, .frame = static_cast<usize>(phase * 0.1F), .phase = phase});
  if (closing_ || nextFace_ || bars_ < openBars) return;
  const auto hidden = static_cast<f32>(reload_) / static_cast<f32>(pageDelay);
  if (!asks()) {
    Conversation::appendWords(draws, art, view, pages_[page_], settings, phase, hidden);
    return;
  }
  const auto& words = *texts().interrogation;
  // Right above the picture.
  appendText(draws, art.title, words.pick, {.anchor = {view.x * 0.5F, bars_ - 11}, .alignment = {0.5F, 0}}, pack(darkGray));
  const auto back = pack(glm::mix(glm::mix(maroon, teal, 0.5F + 0.5F * cosine(phase)), black, hidden));
  const auto tint = pack(glm::mix(glm::mix(fuchsia, orange, 0.5F - 0.5F * cosine(phase)), black, hidden));
  const auto sway = 0.5F * cosine(phase * 4);
  for (usize line = 0; line < 2; ++line) {
    const auto text = upperCase(words.questions.at(round_ * 2 + line));
    const auto top = view.y - firstLine + static_cast<f32>(line) * lineDistance;
    appendText(draws, art.score, text, {.anchor = {17, top + 1.5F}}, back);
    appendText(draws, art.score, text, {.anchor = {15.5F - sway, top - sway}}, line == selected_ ? pack(white) : tint);
  }
}

}
