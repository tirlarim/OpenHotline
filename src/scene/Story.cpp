#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Palette.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <ranges>

namespace openhotline {
namespace {

// The stages of objTutorialHobo.
enum TutorialStage { Arrive, Welcome, PunchSomebody, ExplainBat, UseBat, ExplainGun, UseGun, Farewell, Leave };

// scrGetMessage in rmTutorial.
constexpr SpeechPage welcome[]{
    {"I'm here to tell you how", "to kill people."},
    {"This game is controlled with", "your {move}-keys and MOUSE."},
    {"Press the left mouse button", "to punch. Aim for the face!"},
    {"Once you've knocked someone", "out you have to finish him!"},
    {"To do this you press {execute}.", "You got it? Are you sure?"},
    {"Left mouse button to punch!", "{execute} to finish!"},
    {"Do you understand me?", "Don't mess this up!"}};
constexpr SpeechPage explainBat[]{
    {"Alright, now you should try", "killing the next guy."},
    {"But use the bat in the", "red room over here, ok?"},
    {"Press the right mouse button", "when next to it to take it."},
    {"Then you press the left", "mouse button to swing it!"},
    {"Did that get through your", "thick skull? Did it?"},
    {"Right mouse to pick up!", "Left mouse to swing it!"},
    {"Are you even listening?", "Well get to it then!"}};
constexpr SpeechPage explainGun[]{
    {"Well done! so let's get", "to the guns, shall we?"},
    {"You go and get the shotgun", "in the blue room."},
    {"You do it the same way you", "picked up the bat..."},
    {"Just press the right mouse", "button, can you handle that?"},
    {"Use the {look} button to look ", "for enemies out of view!"},
    {"It is very useful for not", "getting yourself killed!"},
    {"You can press the scroll", "wheel to lock on to enemies."},
    {"Just make sure to place your", "crosshair over them first!"},
    {"Right mouse button to grab!", "{look} to look!"},
    {"Left mouse button to shoot!", "Scroll wheel to lock on!"},
    {"Now go ahead and kill the", "guy in the yellow room!"}};
constexpr SpeechPage farewell[]{
    {"Alright, that about sums", "up the basics. However..."},
    {"There's always more tricks", "to learn!"},
    {"You can throw any weapon", "you pick up..."},
    {"By pressing your right", "mouse button."},
    {"You can use doors to", "knock enemies over."},
    {"Guns are very loud, and will", "alert your foes."},
    {"So plan your moves and use", "melee weapons when you can."},
    {"Goddamn it, you'll just get", "yourself killed anyway..."},
    {"Won't you?", "..."}};

// scrGetMessage in rmDream1. Each mask has its own light and its own face.
constexpr SpeechPage horseGreets[]{
    {"AND WHO DO WE HAVE HERE?", ""}, {"OH, YOU DON'T KNOW", "WHO YOU ARE..?"}, {"MAYBE WE SHOULD LEAVE", "IT THAT WAY?"}};
constexpr SpeechPage roosterKnows[]{
    {"BUT I KNOW YOU.", ""}, {"Look at my face.", "WE'VE MET BEFORE..."}, {"HAVEN'T WE?", ""}};
constexpr SpeechPage owlRejects[]{
    {"I don't know you!", ""}, {"Why are you here?", ""}, {"You're no guest", "of mine!"}};
constexpr SpeechPage horseWarns[]{
    {"Do you really want me to", "reveal who you are?"},
    {"Knowing oneself means", "acknowledging ones actions."},
    {"As of lately you've done ", "some terrible things..."}};
constexpr SpeechPage roosterHints[]{
    {"You don't remember me?", "I'll give you a clue..."},
    {"Does April the 3rd mean", "anything to you?"},
    {"I believe that was the day", "of our first encounter."},
    {"You look like you might be", "remembering something..."},
    {"...", ""}};

// scrGetMessage in rmSequence1.
constexpr SpeechPage message[]{
    {"YOU HAVE ONE NEW MESSAGE!", "*BEEP*"},
    {"HI THIS IS 'TIM' AT THE", "BAKERY. THE COOKIES THAT"},
    {"YOU ORDERED SHOULD BE", "DELIVERED BY NOW..."},
    {"A LIST OF INGREDIENTS ARE", "INCLUDED... MAKE SURE"},
    {"THAT YOU READ THEM", "CAREFULY!"},
    {"...", "*CLICK*"}};
constexpr SpeechPage order[]{
    {"The target is a briefcase.", "Discretion is of essence."},
    {"Leave target at point", "F-32, inside the dumpster."},
    {"Failure is not an option.", "We'll be watching you."}};

// scrGetMessage in rmSequence2.
constexpr SpeechPage babysitter[]{
    {"YOU HAVE ONE NEW MESSAGE!", "*BEEP*"},
    {"HELLO, IT'S 'LINDA'...", "I NEED A BABYSITTER"},
    {"RIGHT AWAY. GOT A FEW", "KIDS THAT NEED TO BE"},
    {"DISCIPLINED HERE. I'M", "AT EAST 7TH STREET."},
    {"MAKE SURE YOU HAVE A", "LONG TALK WITH THEM,"},
    {"I REALLY NEED SOMEONE", "TO GET THROUGH TO"},
    {"THESE RASCALS. AND LIKE", "LAST TIME..."},
    {"PLEASE BE discreet!", "*CLICK*"}};
constexpr SpeechPage newsletter[]{
    {"Thank you for subscribing", "to our newsletter!"},
    {"We appreciate your interest", "in our cause."},
    {"America is a tune. It", "must be sung together."},
    {"-50 blessings", ""}};

// scrGetMessage in rmSequence3.
constexpr SpeechPage meeting[]{
    {"YOU HAVE ONE NEW MESSAGE!", "*BEEP*"},
    {"This is 'Thomas' from the", "methadone clinic."},
    {"We've scheduled a short", "meeting for you tonight."},
    {"We're at NW 184th Street,", "Apt 105. And don't worry..."},
    {"We know discretion is of", "importance to our clients."},
    {"...", "*CLICK*"}};
constexpr SpeechPage sixBodies[]{
    {"...SIX BODIES FOUND ON", "East 7th St..."},
    {"...POLICE SUSPECTS TIES TO", "ILLEGAL DRUG TRADE..."}};
constexpr SpeechPage monster[]{{"...WITNESS CLAIMS SEEING", "MONSTER LEAVING THE SCENE..."}};

// scrGetMessage in rmSequence4.
constexpr SpeechPage appointment[]{
    {"Hi, it's 'Kate' from Hotline", "Miami's Dating Service."},
    {"We have set up a date for", "you this evening."},
    {"SHE'LL BE WAITING FOR YOU", "AT SOUTHWEST 53rd PLACE."},
    {"As usual, make sure you", "wear something fancy."},
    {"...", "*CLICK*"}};
constexpr SpeechPage massacre[]{
    {"...ANOTHER MASSACRE HAS BEEN", "REPORTED ON NW 184th St..."},
    {"...STRING OF GANG RELATED", "VIOLENCE THROUGHOUT MIAMI..."}};

std::span<const SpeechPage> phoneMessage(RoomId home) {
  switch (home) {
    case RoomId::SecondHome: return babysitter;
    case RoomId::ThirdHome: return meeting;
    case RoomId::FourthHome: return appointment;
    default: return message;
  }
}

Speech noteText(HomeNote note) {
  switch (note) {
    case HomeNote::SixBodies: return {sixBodies, Face::Cutting};
    case HomeNote::Monster: return {monster, Face::Cutting};
    case HomeNote::Massacre: return {massacre, Face::Cutting};
    case HomeNote::Newsletter: break;
  }
  return {newsletter, Face::Form};
}

// scrGetMessage in rmStore1.
constexpr SpeechPage smallTalk[]{
    {"Hi there, man! ", "Haven't seen you around."},
    {"Thought something might", "have happened to you."},
    {"You seemed really down over", "losing your girlfriend."},
    {"Don't remember seeing", "you after that..."},
    {"...", ""},
    {"Maybe we should talk", "about something else..."},
    {"So, out for a midnight", "snack, huh?"},
    {"Oh, don't worry about it.", "It's on the house..."},
    {"Good to see you!", "Have a nice night!"}};

// scrGetMessage in rmPizzaHut1.
constexpr SpeechPage pizzaTalk[]{
    {"Hi there, welcome!", ""},
    {"Oh, you don't need to order,", "your pizza's already done."},
    {"Had a feelin you were on", "your way here, heh..."},
    {"Well, let's just leave it at", "that for now, shall we?"},
    {"Don't worry about paying,", "it's on the house!"}};

// scrGetMessage in rmVideoStore1.
constexpr SpeechPage videoTalk[]{
    {"Hey dude!", "Good to see you again!"},
    {"Did you hear about the", "'massacre' the other night?"},
    {"A bunch of ruskies I heard.", "No loss, if you ask me!"},
    {"They say some maniac wearing", "a rubber mask did it!"},
    {"Sounds like a scene straight", "from a slasher flick, heh!"},
    {"Oh yeah, I have the perfect", "film for you!"},
    {"The one on the desk...", "Take it! It's on the house."},
    {"Enjoy yourself, dude!", ""}};

// scrGetMessage in rmBar1.
constexpr SpeechPage barTalk[]{
    {"Hi there, welcome!", "..."},
    {"You don't look well, sir.", "Are you alright?"},
    {"Are you sure it is ok for", "you to be drinking?"},
    {"Alright... Then I will get", "you something special."},
    {"Do you like sweet or sour?", "Maybe you want it bitter?"},
    {"I think I know what you", "want... One moment."}};

Speech clerkTalk(RoomId shop) {
  switch (shop) {
    case RoomId::Bar: return {barTalk, Face::Barkeeper};
    case RoomId::PizzaShop: return {pizzaTalk, Face::Cook};
    case RoomId::VideoStore: return {videoTalk, Face::VideoClerk};
    default: return {smallTalk, Face::Clerk};
  }
}

// Space works like the mouse buttons wherever nobody fights.
bool acts(const WalkInput& input) {
  return input.attackPressed || input.secondaryPressed || input.executePressed;
}

struct DreamSpeech {
  std::span<const SpeechPage> pages;
  usize face;
  glm::vec3 light;
};
constexpr DreamSpeech dream[]{{horseGreets, 1, gm::aqua}, {roosterKnows, 0, gm::yellow}, {owlRejects, 2, gm::red},
                              {horseWarns, 1, gm::aqua}, {roosterHints, 0, gm::yellow}};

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

void WalkSession::say(const Speech& speech) {
  if (conversation_) conversation_->say(speech);
  else conversation_.emplace(speech);
}

void WalkSession::aimLight(glm::vec3 color, f32 target) {
  for (usize index = 0; index < room_->lights.size(); ++index) {
    if (room_->lights[index].color == color) state_.story->lights[index].target = target;
  }
}

bool WalkSession::storyLocked() const {
  return state_.story && (state_.story->over || (room_->id == RoomId::Dream && state_.story->stage > 0));
}

void WalkSession::stepStory(const WalkInput& input) {
  if (!state_.story) return;
  auto& story = *state_.story;
  for (auto& light : story.lights) light.strength += std::clamp(light.target - light.strength, -0.05F, 0.05F);
  if (story.over) return;
  if (room_->id == RoomId::Tutorial) stepTutorial();
  else if (room_->id == RoomId::Dream) stepDream(input);
  else if (room_->home) stepHome(input);
  else if (room_->shop) stepShop(input);
}

CollisionShape WalkSession::reach() const {
  return collisionShape(room_->playerMask, position_ + 12.0F * directionVector(facing_));
}

bool WalkSession::giftReady() const {
  return room_->shop->serve.empty() || state_.story->serveSteps >= drinkStops;
}

void WalkSession::stepShop(const WalkInput& input) {
  auto& story = *state_.story;
  const auto& shop = *room_->shop;
  if (story.greeted && !conversation_ && !shop.serve.empty()) ++story.serveSteps;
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
  if (story.giftTaken || (!shop.serve.empty() && story.serveSteps < drinkAppears)) return;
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
  arrow.rotation = shop.giftSide.x > 0 ? -90 : 180;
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
  if (!acts(input) || conversation_ || dateSteps_) return;
  const auto& home = *room_->home;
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
    if (story.notesRead.test(index) || !overlaps(reach(), home.papers[index].bounds)) continue;
    story.notesRead.set(index);
    say(noteText(home.papers[index].note));
    return;
  }
  if (home.openBox.empty() || story.package == PackageState::Empty || !overlaps(reach(), home.boxBounds)) return;
  if (story.package == PackageState::Closed) {
    story.package = PackageState::Open;
    state_.sounds.push_back(Sound::Box);
  } else {
    story.package = PackageState::Empty;
    inventory_.order = true;
    say({order, Face::Letter});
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
    if (!story.notesRead.test(index) && glm::distance(position_, sheet.position) < 24) {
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
      say({welcome, Face::Hobo});
      next(Welcome);
      break;
    case Welcome:
      if (!talking()) next(PunchSomebody);
      break;
    case PunchSomebody:
      if (remainingEnemies() >= 3 || executing() || !waited()) break;
      say({explainBat, Face::Hobo});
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
      say({explainGun, Face::Hobo});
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
      say({farewell, Face::Hobo});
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
  if (index >= std::size(dream)) {
    story.over = true;
    return;
  }
  const auto& speech = dream[index];
  for (const auto& light : room_->lights) aimLight(light.color, light.color == speech.light ? 1.0F : 0.0F);
  say({speech.pages, Face::Dream, speech.face});
  ++story.stage;
}

std::optional<glm::vec2> WalkSession::speakerPosition() const {
  if (const auto& producer = state_.producer) {
    return producer->phase == ProducerPhase::Dead ? room_->producer->girl.front().position : producer->position - glm::vec2(0, 32);
  }
  // The clerk talks to a player in the picture.
  if (room_->shop) return position_;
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
  if (!state_.story || room_->id != RoomId::Dream) return std::nullopt;
  for (usize index = 0; index < room_->lights.size(); ++index) {
    if (state_.story->lights[index].target == 1) return room_->lights[index].color;
  }
  return std::nullopt;
}

std::vector<ViewLight> WalkSession::viewLights(glm::vec2 viewSize) const {
  std::vector<ViewLight> result;
  if (!state_.story || room_->lights.empty()) return result;
  const auto add = [&](glm::vec2 position, f32 radius, glm::vec3 color, bool person) {
    result.push_back({viewPosition(position, viewSize), radius, color, person});
  };
  for (usize index = 0; index < room_->lights.size(); ++index) {
    const auto& light = room_->lights[index];
    if (const auto strength = state_.story->lights[index].strength; strength > 0) add(light.position, light.radius, light.color * strength, false);
  }
  constexpr f32 personRadius = 32;
  if (!dead()) add(position_, personRadius, gm::gray, true);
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
