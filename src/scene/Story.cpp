#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Palette.hpp"
#include "Texts.hpp"
#include "errors/RuntimeError.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <ranges>

namespace oh {
namespace {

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

// The stages of objTutorialHobo.
enum TutorialStage { Arrive, Welcome, PunchSomebody, ExplainBat, UseBat, ExplainGun, UseGun, Farewell, Leave };

const std::vector<std::string>& phoneMessage(RoomId home) {
  switch (home) {
    case RoomId::SecondHome: return texts().speeches->phone_babysitter;
    case RoomId::ThirdHome: return texts().speeches->phone_clinic;
    case RoomId::FourthHome: return texts().speeches->phone_date;
    case RoomId::FifthHome: return texts().speeches->phone_outage;
    case RoomId::SixthHome: return texts().speeches->phone_vermin;
    case RoomId::SeventhHome: return texts().speeches->phone_hotel;
    case RoomId::EighthHome: return texts().speeches->phone_flood;
    case RoomId::NinthHome: return texts().speeches->phone_club;
    case RoomId::TenthHome: return texts().speeches->phone_open_house;
    case RoomId::EleventhHome: return texts().speeches->phone_sauna;
    case RoomId::TwelfthHome: return texts().speeches->phone_office;
    case RoomId::BikerHome: return texts().speeches->phone_parcel;
    case RoomId::SecondBikerHome: return texts().speeches->phone_jane;
    case RoomId::ThirdBikerHome: return texts().speeches->phone_tombstone;
    case RoomId::Apartment: return texts().speeches->phone_bakery;
    default: throw RuntimeError("The answering machine in {} has no message", roomName(home));
  }
}

Speech noteText(HomeNote note) {
  switch (note) {
    case HomeNote::SixBodies: return {texts().speeches->cutting_six_bodies, Face::Cutting};
    case HomeNote::Monster: return {texts().speeches->cutting_monster, Face::Cutting};
    case HomeNote::Massacre: return {texts().speeches->cutting_massacre, Face::Cutting};
    case HomeNote::Producer: return {texts().speeches->cutting_producer, Face::Cutting};
    case HomeNote::Bomb: return {texts().speeches->cutting_bomb, Face::Cutting};
    case HomeNote::ShootOut: return {texts().speeches->cutting_shoot_out, Face::Cutting};
    case HomeNote::MaskMurders: return {texts().speeches->cutting_mask_murders, Face::Cutting};
    case HomeNote::PoliceFiles: return {texts().speeches->police_files, Face::Files};
    case HomeNote::Newsletter: break;
  }
  return {texts().speeches->newsletter, Face::Form};
}

Speech clerkTalk(RoomId shop) {
  switch (shop) {
    case RoomId::SecondBar: return {texts().speeches->sad_barkeeper, Face::Barkeeper};
    case RoomId::ThirdBar: return {texts().speeches->bar_stranger, Face::Assassin};
    case RoomId::Bar: return {texts().speeches->barkeeper, Face::Barkeeper};
    case RoomId::PizzaShop: return {texts().speeches->pizza_clerk, Face::Cook};
    case RoomId::SecondPizzaShop: return {texts().speeches->gloomy_cook, Face::Cook};
    case RoomId::ThirdPizzaShop: return {texts().speeches->cook_killer, Face::Assassin};
    case RoomId::ThirdVideoStore: return {texts().speeches->familiar_stranger, Face::Assassin};
    case RoomId::SecondVideoStore: return {texts().speeches->excited_clerk, Face::VideoClerk};
    case RoomId::VideoStore: return {texts().speeches->video_clerk, Face::VideoClerk};
    case RoomId::Store: return {texts().speeches->store_clerk, Face::Clerk};
    case RoomId::SecondStore: return {texts().speeches->worried_clerk, Face::Clerk};
    default: throw RuntimeError("The clerk in {} has nothing to say", roomName(shop));
  }
}

// Space works like the mouse buttons wherever nobody fights.
bool acts(const WalkInput& input) {
  return input.attackPressed || input.secondaryPressed || input.executePressed;
}

struct DreamSpeech {
  std::vector<std::string> textdata::SpeechesT::*pages;
  usize face;
  glm::vec3 light;
};
// Each mask has its own light and its own face.
constexpr DreamSpeech dream[]{{&textdata::SpeechesT::dream_horse_greets, 1, gm::aqua}, {&textdata::SpeechesT::dream_rooster_knows, 0, gm::yellow},
                              {&textdata::SpeechesT::dream_owl_rejects, 2, gm::red}, {&textdata::SpeechesT::dream_horse_warns, 1, gm::aqua},
                              {&textdata::SpeechesT::dream_rooster_hints, 0, gm::yellow}};
constexpr DreamSpeech secondDream[]{{&textdata::SpeechesT::dream_horse_returns, 1, gm::aqua}, {&textdata::SpeechesT::dream_rooster_doubts, 0, gm::yellow},
                                    {&textdata::SpeechesT::dream_owl_insults, 2, gm::red}, {&textdata::SpeechesT::dream_horse_wonders, 1, gm::aqua},
                                    {&textdata::SpeechesT::dream_rooster_asks, 0, gm::yellow}};

constexpr DreamSpeech thirdDream[]{{&textdata::SpeechesT::dream_horse_worries, 1, gm::aqua}, {&textdata::SpeechesT::dream_owl_leaves, 2, gm::red},
                                   {&textdata::SpeechesT::dream_rooster_refuses, 0, gm::yellow}, {&textdata::SpeechesT::dream_horse_advises, 1, gm::aqua},
                                   {&textdata::SpeechesT::dream_rooster_predicts, 0, gm::yellow}};

// The player stops in front of the three chairs.
constexpr f32 dreamLine = 148;
constexpr i32 dreamPause = 20;
constexpr i32 skipDelay = 30;

constexpr i32 tutorialPause = 30;

// The barkeeper puts the glass down in the 21st frame of his animation, and it slides for a quarter of a second.
constexpr f32 serveSpeed = 0.1F;
constexpr i32 drinkAppears = 210;
constexpr i32 drinkStops = drinkAppears + 15;

}

void WalkSession::say(const Speech& original) {
  const auto speech = masked_ && mask_ == philMask ? inFrench(original) : original;
  if (conversation_) conversation_->say(speech);
  else conversation_.emplace(speech);
  bossSpeaks_ = false;
}

void WalkSession::sayAsBoss(BossTalk talk, const Speech& speech) {
  const auto index = static_cast<usize>(talk);
  if (skipsHeardTalks_ && heardTalks_.test(index)) return;
  heardTalks_.set(index);
  say(speech);
  bossSpeaks_ = true;
}

void WalkSession::rememberTalks(const BossTalks& heard, bool skip) {
  heardTalks_ = heard;
  skipsHeardTalks_ = skip;
}

void WalkSession::cutBossTalk() {
  if (bossSpeaks_) conversation_.reset();
}

void WalkSession::aimLight(glm::vec3 color, f32 target) {
  for (usize index = 0; index < room_->lights.size(); ++index) {
    if (room_->lights[index].color == color) state_.story->lights[index].target = target;
  }
}

bool WalkSession::storyLocked() const {
  // objPlayerMouseHouse is not active any more as soon as the murderer speaks, nor at the end of the dream.
  if ((state_.murder && state_.murder->phase != MurderState::Phase::Waiting) || (state_.coma && state_.coma->ends())) return true;
  return state_.story && (state_.story->over || (inDream(room_->id) && state_.story->stage > 0));
}

void WalkSession::stepStory(const WalkInput& input) {
  if (!state_.story) return;
  auto& story = *state_.story;
  for (auto& light : story.lights) light.strength += std::clamp(light.target - light.strength, -0.05F, 0.05F);
  if (story.over) return;
  stepWardrobe(input, acts(input));
  if (room_->id == RoomId::Tutorial) stepTutorial();
  else if (inDream(room_->id)) stepDream(input);
  else if (room_->home) stepHome(input);
  else if (room_->shop) stepShop(input);
  else if (room_->crocodile) stepSewer(input);
  else if (state_.murder) stepMurder();
  else if (state_.coma) stepComa();
  else meetJanitor();
}

CollisionShape WalkSession::reach() const {
  return collisionShape(room_->playerMask, position_ + 12.0F * directionVector(facing_));
}

bool WalkSession::giftReady() const {
  const auto& shop = *room_->shop;
  return shop.givesAway() && (shop.serve.empty() || state_.story->serveSteps >= drinkStops);
}

void WalkSession::stepShop(const WalkInput& input) {
  if (state_.delusion) {
    stepDelusion(acts(input));
    return;
  }
  auto& story = *state_.story;
  const auto& shop = *room_->shop;
  // The man with the cigarette breathes out at the end of his animation.
  for (const auto& decoration : room_->decorations) {
    if (!decoration.smokes || story.threat != StoryState::Threat::Present) continue;
    const auto cycle = static_cast<i32>(decoration.pause + static_cast<f32>(decoration.frames.size()) / decoration.frameSpeed);
    const auto passed = state_.effects.ticks + static_cast<i32>(decoration.firstFrame / decoration.frameSpeed);
    if (passed % cycle == cycle - 1) exhaleSmoke(state_.effects, decoration.frames.front().position, decoration.frames.front().rotation);
  }
  if (story.threat == StoryState::Threat::Present && story.greeted && !conversation_) {
    story.threat = StoryState::Threat::Over;
    room_->updateGeometry(state_);
  }
  if (story.greeted && !conversation_ && !shop.serve.empty()) ++story.serveSteps;
  meetDogOwner();
  passDeadTable();
  if (!acts(input) || conversation_) return;
  if (!story.greeted) {
    if (!overlaps(collisionShape(room_->playerMask, position_), shop.counter)) return;
    story.greeted = true;
    say(clerkTalk(room_->id));
  } else if (!story.giftTaken && giftReady() && overlaps(reach(), shop.giftBounds)) {
    story.giftTaken = true;
    state_.sounds.push_back(Sound::PickUp);
  }
}

void WalkSession::appendShopDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.story || !room_->shop) return;
  const auto& shop = *room_->shop;
  const auto& story = *state_.story;
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  const auto floating = [&](SpriteDraw pose, f32 lift) {
    auto shadow = pose;
    shadow.color = 0x80000000;
    draws.push_back(std::move(shadow));
    pose.position += glm::vec2(lift);
    draws.push_back(std::move(pose));
  };
  const auto serving = static_cast<usize>(static_cast<f32>(story.serveSteps) * serveSpeed);
  const auto& clerk = story.serveSteps > 0 && serving < shop.serve.size() ? shop.serve[serving]
                                                                          : shop.clerk[static_cast<usize>(ticks * shop.clerkSpeed) % shop.clerk.size()];
  floating(clerk, -1);
  if (!story.greeted) {
    auto arrow = shop.arrow;
    arrow.position = clerk.position + shop.front * (16 - 3 * gm::cosine(ticks * 8));
    arrow.rotation = directionOf(shop.front) - 90;
    draws.push_back(std::move(arrow));
  }
  if (!shop.givesAway() || story.giftTaken || (!shop.serve.empty() && story.serveSteps < drinkAppears)) return;
  if (!giftReady()) {
    auto drink = shop.gift;
    const auto left = static_cast<f32>(drinkStops - story.serveSteps);
    drink.position.y -= 0.05F * left * (left - 1);
    floating(std::move(drink), -0.3F);
    return;
  }
  const bool offered = story.greeted && !conversation_;
  if (!offered) {
    floating(shop.gift, -0.3F);
    return;
  }
  appendTreasure(draws, shop.gift, ticks * 4);
  auto arrow = shop.arrow;
  arrow.position = shop.gift.position + shop.giftSide * (12 + 4 * gm::cosine(ticks * 8));
  arrow.rotation = directionOf(-shop.giftSide) + 90;
  draws.push_back(std::move(arrow));
}

void WalkSession::stepHome(const WalkInput& input) {
  auto& story = *state_.story;
  if (story.onPhone) {
    ++story.phoneSteps;
    if (!talking()) {
      story.onPhone = false;
      story.machineOn = false;
    }
  }
  meetKitchenCorpse();
  if (!acts(input) || conversation_ || dateSteps_) return;
  const auto& home = *room_->home;
  // In the source the biker takes the call up to 32 pixels above his telephone, even with his back to it, but not from its
  // other sides. Here he reaches for it like the first player.
  if (story.machineOn && overlaps(reach(), home.machineBounds)) {
    const bool first = room_->id == RoomId::Apartment;
    say({phoneMessage(room_->id), Face::Phone});
    // Only the first order comes with the mail. Later the message itself opens the car.
    if (!first) inventory_.order = true;
    story.onPhone = true;
    story.phoneSteps = 0;
    state_.sounds.push_back(Sound::Phone);
    return;
  }
  for (usize index = 0; index < home.papers.size(); ++index) {
    const auto& paper = home.papers[index];
    const bool files = paper.note == HomeNote::PoliceFiles;
    // The player stands in the middle of the files.
    if (story.notesRead.test(index) || !overlaps(files ? collisionShape(room_->playerMask, position_) : reach(), paper.bounds)) continue;
    story.notesRead.set(index);
    say(noteText(paper.note));
    // Nobody calls any more. The address of the club is in the files.
    if (files) inventory_.order = true;
    return;
  }
  if (home.openBox.empty() || story.package == PackageState::Empty || !overlaps(reach(), home.boxBounds)) return;
  if (story.package == PackageState::Closed) {
    story.package = PackageState::Open;
    state_.sounds.push_back(Sound::Box);
  } else {
    story.package = PackageState::Empty;
    inventory_.order = true;
    say({texts().speeches->letter_order, Face::Letter});
    state_.sounds.push_back(Sound::PickUp);
  }
}

void WalkSession::appendHomeDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.story || !room_->home) return;
  const auto& home = *room_->home;
  const auto& story = *state_.story;
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  const auto arrow = [&](glm::vec2 position, f32 frame) {
    auto sign = home.arrow[static_cast<usize>(frame) % home.arrow.size()];
    sign.position = position + glm::vec2(0, 3 * gm::cosine(ticks * 6) - 16);
    draws.push_back(std::move(sign));
  };
  const auto frame = story.machineOn ? static_cast<usize>(ticks * 0.5F) % home.machine.size() : 0;
  const auto& machine = story.onPhone ? home.machineOff : home.machine[frame];
  if (story.machineOn) {
    constexpr auto size = static_cast<f32>(lightTextureSize);
    draws.push_back({.texture = lightTexture, .position = machine.position, .origin = glm::vec2(size * 0.5F),
                     .scale = glm::vec2(45 / size), .color = gm::pack(gm::darkGray), .depth = machine.depth});
  }
  auto shade = machine;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(machine);
  if (story.machineOn && !story.onPhone) arrow(machine.position, static_cast<f32>(frame * 2));

  for (usize index = 0; index < home.papers.size(); ++index) {
    auto sheet = home.papers[index].sheet;
    const bool files = home.papers[index].note == HomeNote::PoliceFiles;
    const bool near = files ? overlaps(collisionShape(room_->playerMask, position_), home.papers[index].bounds) : glm::distance(position_, sheet.position) < 24;
    if (files && !near && !story.notesRead.test(index)) {
      auto sign = home.arrow.front();
      sign.position = sheet.position + glm::vec2(9 + 3 * gm::cosine(ticks * 4), 0);
      sign.rotation = -90;
      draws.push_back(std::move(sign));
    }
    if (!story.notesRead.test(index) && near) {
      auto below = sheet;
      below.color = 0x80000000;
      draws.push_back(std::move(below));
      sheet.position.y -= std::abs(1.5F * gm::cosine(ticks * 4));
    }
    draws.push_back(std::move(sheet));
  }
  if (home.openBox.empty()) return;

  // The closed box floats over its shadow after the message has been heard.
  const bool closed = story.package == PackageState::Closed;
  const auto& box = closed ? home.box : home.openBox.at(story.package == PackageState::Open ? 1 : 0);
  if (closed && !story.machineOn) {
    appendTreasure(draws, box, ticks * 4);
    arrow(box.position, ticks);
    return;
  }
  auto shadow = box;
  if (story.package == PackageState::Empty) shadow.position += glm::vec2(1, 1);
  shadow.color = 0x80000000;
  draws.push_back(std::move(shadow));
  auto pose = box;
  if (story.package != PackageState::Empty) pose.position += glm::vec2(-1);
  draws.push_back(std::move(pose));
  if (!story.machineOn && story.package != PackageState::Empty) arrow(box.position, ticks);
}

void WalkSession::stepTutorial() {
  auto& story = *state_.story;
  const auto turn = std::remainder(directionOf(position_ - room_->speaker->position) - story.speakerAngle, 360.0F);
  story.speakerAngle += std::clamp(turn, -5.0F, 5.0F);

  const auto unlockDoors = [&](auto&& chosen) {
    for (usize index = 0; index < state_.doors.size(); ++index) {
      if (chosen(room_->doors[index])) state_.doors[index].unlocked = true;
    }
    room_->updateGeometry(state_);
  };
  // Counts the steps while the condition holds.
  const auto waited = [&] { return story.wait-- <= 0; };
  const auto next = [&](i32 stage) {
    story.stage = stage;
    story.wait = tutorialPause;
  };
  const auto speakerX = room_->speaker->position.x;
  switch (story.stage) {
    case Arrive:
      if (!waited()) break;
      say({texts().speeches->tutorial_welcome, Face::Hobo});
      next(Welcome);
      break;
    case Welcome:
      if (!talking()) next(PunchSomebody);
      break;
    case PunchSomebody:
      if (remainingEnemies() >= 3 || executing() || !waited()) break;
      say({texts().speeches->tutorial_bat, Face::Hobo});
      aimLight(gm::red, 1);
      next(ExplainBat);
      break;
    case ExplainBat:
      if (talking()) break;
      aimLight(gm::red, 0.8F);
      unlockDoors([&](const DoorDefinition& door) { return !door.horizontal && door.draw.position.x > speakerX; });
      next(UseBat);
      break;
    case UseBat:
      if (remainingEnemies() >= 2 || executing() || !waited()) break;
      say({texts().speeches->tutorial_gun, Face::Hobo});
      aimLight(gm::aqua, 1);
      next(ExplainGun);
      break;
    case ExplainGun:
      if (talking()) break;
      aimLight(gm::aqua, 0.8F);
      // GMX opens the yellow room in the first step of the next stage.
      unlockDoors([](const DoorDefinition&) { return true; });
      next(UseGun);
      break;
    case UseGun:
      if (inventory_.weapon == WeaponKind::Shotgun) aimLight(gm::yellow, 0.8F);
      if (remainingEnemies() > 0 || executing()) break;
      say({texts().speeches->tutorial_farewell, Face::Hobo});
      next(Farewell);
      break;
    case Farewell:
      if (talking()) break;
      story.over = true;
      story.stage = Leave;
      break;
    default: break;
  }
}

void WalkSession::stepDream(const WalkInput& input) {
  auto& story = *state_.story;
  // Holding RMB wakes the player up. It also skips the words of the moment.
  story.skip = input.secondaryHeld ? story.skip + 1 : 0;
  if (story.skip > skipDelay) {
    story.over = true;
    return;
  }
  if (story.stage == 0) {
    if (position_.y >= dreamLine) return;
    story.stage = 1;
  }
  if (talking() || story.wait-- > 0) return;
  story.wait = dreamPause;
  const auto index = static_cast<usize>(story.stage) - 1;
  const std::span<const DreamSpeech> speeches = room_->id == RoomId::SecondDream ? std::span(secondDream) :
                                                room_->id == RoomId::ThirdDream ? std::span(thirdDream) : std::span(dream);
  if (index >= speeches.size()) {
    story.over = true;
    return;
  }
  const auto& speech = speeches[index];
  for (const auto& light : room_->lights) aimLight(light.color, light.color == speech.light ? 1.0F : 0.0F);
  say({(*texts().speeches).*speech.pages, Face::Dream, speech.face});
  ++story.stage;
}

std::optional<glm::vec2> WalkSession::speakerPosition() const {
  if (state_.prison) {
    const auto chief = std::ranges::find(state_.enemies, EnemyKind::Chief, &EnemyState::kind);
    const bool speech = state_.prison->chief == PrisonState::Chief::Speech && chief != state_.enemies.end();
    return speech ? chief->position : state_.prison->prisoner;
  }
  if (const auto& producer = state_.producer) {
    return producer->phase == ProducerPhase::Dead ? room_->producer->girl.front().position : producer->position - glm::vec2(0, 32);
  }
  if (state_.ritual) return room_->ritual->victim;
  if (state_.owner) return state_.owner->position - glm::vec2(0, 32);
  if (room_->deadTable && state_.story->corpseMet) return room_->deadTable->frames.front().position;
  if (state_.van) return state_.van->driver;
  if (const auto& hall = state_.hall) {
    if (hall->phase == HallPhase::Call) return std::nullopt;
    return hall->looksAtPhone() ? room_->hall->phone.front().position : hall->phase == HallPhase::Challenge ? hall->guard.position : hall->boss;
  }
  if (state_.balcony) return room_->balcony->oldMan;
  // The clerk talks to a player in the picture.
  if (state_.delusion && state_.delusion->phase == DelusionState::Phase::Gurgle) return room_->delusion->corpse.front().position;
  if (room_->shop) return position_;
  if (state_.murder) return state_.murder->phase == MurderState::Phase::Waiting ? position_ : room_->murderer->position;
  if (state_.coma) return room_->coma->speaker.front().position;
  if (state_.story) {
    // The camera prefers a bright light to the person who speaks.
    for (usize index = 0; index < room_->lights.size(); ++index) {
      if (state_.story->lights[index].target == 1) return room_->lights[index].position;
    }
    return room_->speaker ? std::optional(room_->speaker->position) : std::nullopt;
  }
  const auto hobo = std::ranges::find(state_.enemies, EnemyKind::Hobo, &EnemyState::kind);
  return hobo == state_.enemies.end() ? std::nullopt : std::optional(hobo->position);
}

std::optional<glm::vec3> WalkSession::panelColor() const {
  if (!state_.story || !inDream(room_->id)) return std::nullopt;
  for (usize index = 0; index < room_->lights.size(); ++index) {
    if (state_.story->lights[index].target == 1) return room_->lights[index].color;
  }
  return std::nullopt;
}

std::vector<ViewLight> WalkSession::viewLights(glm::vec2 viewSize) const {
  std::vector<ViewLight> result;
  appendSpots(result, viewSize);
  if (!state_.story || room_->lights.empty()) return result;
  const auto add = [&](glm::vec2 position, f32 radius, glm::vec3 color, bool person) {
    result.push_back({viewPosition(position, viewSize), radius, color, person});
  };
  for (usize index = 0; index < room_->lights.size(); ++index) {
    const auto& light = room_->lights[index];
    if (const auto strength = state_.story->lights[index].strength; strength > 0) add(light.position, light.radius, light.color * strength, false);
  }
  constexpr f32 personRadius = 32;
  if (!dead() && !(state_.coma && state_.coma->phase == ComaState::Phase::Dead)) add(position_, personRadius, gm::gray, true);
  if (room_->speaker) add(room_->speaker->position, personRadius, gm::gray, true);
  for (const auto& enemy : state_.enemies) {
    if (enemy.active && !enemy.corpse && !enemy.knockedOut) add(enemy.position, personRadius, gm::gray, true);
  }
  return result;
}

void WalkSession::appendStoryDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.story || !room_->speaker) return;
  const auto& speaker = *room_->speaker;
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  auto pose = speaker.frames[talking() ? static_cast<usize>(ticks * 0.1F) % speaker.frames.size() : 0];
  pose.position = speaker.position;
  pose.rotation = state_.story->speakerAngle;
  draws.push_back(std::move(pose));

  const auto bob = 3 * gm::cosine(ticks * 8);
  const auto arrow = [&](glm::vec2 position) {
    auto sign = speaker.arrow;
    sign.position = position + glm::vec2(0, bob);
    draws.push_back(std::move(sign));
  };
  const auto overWeapon = [&](WeaponKind kind) {
    for (const auto& weapon : state_.weapons) {
      if (weapon.kind == kind && weapon.speed == 0) arrow(weapon.position - glm::vec2(0, 6));
    }
  };
  const auto stage = state_.story->stage;
  if (stage == ExplainBat || stage == UseBat) overWeapon(WeaponKind::Bat);
  if (stage == ExplainGun || stage == UseGun) overWeapon(WeaponKind::Shotgun);
  if (stage == UseGun) {
    for (const auto& enemy : state_.enemies) {
      if (enemy.active && !enemy.corpse && !enemy.knockedOut) arrow({enemy.position.x, 208});
    }
  }
}

}
