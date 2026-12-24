#include "GameLoop.hpp"
#include "Texts.hpp"
#include <fmt/format.h>
#include <algorithm>
#include <utility>

namespace oh {
namespace {

// From the USB keyboard table, like the codes of the settings.
constexpr i32 returnKey = 40;
constexpr i32 escapeKey = 41;
constexpr i32 tabKey = 43;
constexpr i32 spaceKey = 44;
constexpr i32 inspectorKey = 58;

}

GameLoop::GameLoop(GameHost& host, const std::filesystem::path& rooms, std::optional<RoomId> start, const GameProgress& progress, Settings settings, std::optional<u32> seed)
    : host_(host), rooms_(rooms), start_(start), settings_(std::move(settings)), frontArt_(loadFrontEndArt(rooms)),
      run_(roomPath(rooms, start.value_or(RoomId::StationEntrance)), progress, seed) {
  run_.startWithMaskMenu();
  run_.setSettings(settings_);
}

void GameLoop::begin() {
  if (start_) showCurrent();
  else showTitle(FrontEnd::Start::Splash);
  previous_ = host_.now();
}

void GameLoop::showCurrent() {
  if (mode() == Mode::Menu || run_.showsScene()) host_.showScenes();
  else host_.showRoom(run_.room());
}

void GameLoop::showTitle(FrontEnd::Start start) {
  host_.hideInspector();
  front_.emplace(frontArt_, run_.progress(), settings_, start, host_.quits());
  showCurrent();
}

// Enter and Space confirm in every menu, whatever the player bound.
bool GameLoop::confirms() const {
  return mode() != Mode::Game || run_.results() || run_.credits() || run_.lastRide() || run_.player().choosingMask() || run_.player().talking();
}

void GameLoop::press(const Key& key) {
  const auto is = [&](Control control) { return key.code == settings_.key(control).code; };
  if (mode() == Mode::Menu) frontKey_ = key;
  if (key.code == escapeKey) back_ = true;
  if (mode() != Mode::Menu && (key.code == inspectorKey || key.code == tabKey)) {
    host_.toggleInspector();
    redraws_ = true;
  }
  const bool taken = host_.inspector().keyboard;
  if (is(Control::Restart) && mode() == Mode::Game && (run_.results() || !taken)) retry_ = true;
  if (is(Control::Execute) && !taken) pending_.executePressed = true;
  // A trackpad has no wheel to press.
  if (is(Control::Lock) && !taken) pending_.lockPressed = true;
  if (confirms() && (key.code == returnKey || key.code == spaceKey)) pending_.executePressed = true;
}

void GameLoop::press(Button button) {
  if (host_.inspector().mouse) return;
  switch (button) {
    case Button::Left: pending_.attackPressed = true; break;
    case Button::Right: pending_.secondaryPressed = true; break;
    case Button::Middle: pending_.lockPressed = true; break;
  }
}

void GameLoop::press(PadInput input) {
  if (mode() == Mode::Menu) frontButton_ = input;
}

void GameLoop::release(Button button) {
  if (button == Button::Right && !host_.inspector().mouse) pending_.secondaryReleased = true;
}

void GameLoop::tap(glm::vec2 place) {
  if (!host_.inspector().mouse) pending_.tap = place;
}

bool GameLoop::advance() {
  if (std::exchange(back_, false)) goBack();
  const auto request = host_.takeInspectorRequest();
  const bool retry = std::exchange(retry_, false);
  if (request.restarts() || retry) restart(request);
  keepTime();
  readInput();
  if (!stepAll()) return false;
  if (host_.inspector().paused && mode() == Mode::Game) {
    if (request.step) stepRoom();
    pending_ = {};
  }
  look_ = pause_ ? pause_->look : input_.look;
  return true;
}

// The player has pressed Escape.
void GameLoop::goBack() {
  if (mode() == Mode::Menu) {
    frontBack_ = true;
  } else if (run_.credits() || run_.lastRide()) {
    // Nothing is left to pause.
    run_.leaveCredits();
  } else if (pause_) {
    pause_->back = true;
  } else {
    pause_ = Pause{.menu = PauseMenu(run_.progress().letters, run_.progress().puzzleSolved), .amount = frozen() ? 1.0F : motion(), .look = look_};
    // Nothing steps behind the menu, so nothing else ends the noise and the alarm there.
    host_.stop(Sound::Noise);
    host_.stop(Sound::Alarm);
    pending_ = {};
    redraws_ = true;
  }
}

// A trial of the inspector, or another try after a death.
void GameLoop::restart(const InspectorRequest& request) {
  pause_.reset();
  const auto& room = run_.room();
  const bool showedScene = run_.showsScene();
  bool reload = false;
  if (request.runTrial) reload = startTrial(run_, *request.runTrial);
  else if (request.combatTrial) run_.setTrial(makeCombatTrial(room, request.combatTrial->first, request.combatTrial->second));
  else if (request.aiTrial) run_.setTrial(makeAiTrial(room, *request.aiTrial));
  else if (request.doorTrial) run_.setTrial(makeDoorTrial(room, request.doorTrial->first, request.doorTrial->second));
  else if (request.reset) run_.resetRoom();
  else run_.retry();
  // A retry in the same room keeps the pictures of its layers.
  if (reload || run_.showsScene() != showedScene) showCurrent();
  pending_ = {};
  elapsed_ = 0;
  previous_ = host_.now();
  redraws_ = true;
}

void GameLoop::keepTime() {
  const auto now = host_.now();
  elapsed_ += std::min(now - previous_, maxSteps * stepTime);
  heard_ = settings_.backgroundSound || host_.focused();
  constexpr f32 fadeSeconds = 0.25F;
  const auto faded = static_cast<f32>(now - previous_) / 1e9F / fadeSeconds;
  loudness_ = std::clamp(loudness_ + (heard_ ? faded : -faded), 0.0F, 1.0F);
  if (!heard_) {
    // These recordings are long enough to go on for a while.
    host_.stop(Sound::Noise);
    host_.stop(Sound::Alarm);
  }
  previous_ = now;
}

void GameLoop::readInput() {
  input_ = host_.heldInput(run_.room().view, settings_);
  const auto inspector = host_.inspector();
  run_.setInvulnerable(inspector.invulnerable);
  if (inspector.keyboard) {
    input_.movement = {0, 0};
    input_.lookFurther = false;
  }
  if (inspector.mouse) {
    input_.look.reset();
    input_.attackHeld = input_.secondaryHeld = false;
  }
  // A click outside of the picture is no click in the game. A finger always touches the picture, and a gamepad has no pointer.
  if (!input_.look && !input_.assist && !input_.pad) pending_.attackPressed = pending_.secondaryPressed = pending_.secondaryReleased = pending_.lockPressed = false;
  if (inspector.keyboard || !host_.focused()) pending_.executePressed = false;
}

bool GameLoop::stepAll() {
  while (elapsed_ >= stepTime) {
    elapsed_ -= stepTime;
    ++steps_;
    auto next = Next::Step;
    switch (mode()) {
      case Mode::Menu: next = stepMenu(); break;
      case Mode::Pause: next = stepPause(); break;
      case Mode::Game: next = stepGame(); break;
    }
    if (next == Next::Quit) return false;
    if (next == Next::Frame) break;
  }
  return true;
}

GameLoop::Next GameLoop::stepMenu() {
  const bool splash = front_->splash();
  const auto choice = front_->step({.direction = input_.movement,
                                    .confirm = pending_.attackPressed || pending_.executePressed,
                                    .back = std::exchange(frontBack_, false),
                                    .key = std::exchange(frontKey_, std::nullopt),
                                    .button = std::exchange(frontButton_, std::nullopt),
                                    .touch = input_.assist,
                                    .pad = input_.pad,
                                    .click = menuClick(),
                                    .drag = input_.drag,
                                    .view = input_.view});
  pending_ = {};
  if (heard_) host_.play(front_->sounds(), static_cast<f32>(front_->settings().sound) / 100);
  if (splash && !front_->splash()) {
    for (const auto sound : SplashScreen::allSounds()) host_.stop(sound);
  }
  if (front_->settings() != settings_) {
    settings_ = front_->settings();
    host_.changeSettings(settings_);
    run_.setSettings(settings_);
  }
  if (!choice) return Next::Step;
  if (choice == FrontEndChoice::Quit) return Next::Quit;
  const auto chapter = front_->chapter();
  front_.reset();
  if (choice == FrontEndChoice::Chapter) run_.startChapter(chapter);
  else if (choice == FrontEndChoice::NewGame) run_.startMission(roomPath(rooms_, RoomId::Tutorial));
  else run_.startStory(chapter);
  showCurrent();
  elapsed_ = 0;
  return Next::Frame;
}

std::optional<glm::vec2> GameLoop::menuClick() const {
  // A finger taps a place. The mouse clicks where it points.
  if (pending_.tap) return pending_.tap;
  return pending_.attackPressed ? input_.look : std::nullopt;
}

GameLoop::Next GameLoop::stepPause() {
  const auto choice = pause_->menu.step({.vertical = input_.movement.y,
                                         .confirm = pending_.attackPressed || pending_.executePressed,
                                         .back = std::exchange(pause_->back, false),
                                         .pointer = input_.look,
                                         .pressed = pending_.attackPressed,
                                         .held = input_.attackHeld,
                                         .click = menuClick()});
  pending_ = {};
  if (const auto& puzzle = pause_->menu.puzzle()) {
    if (puzzle->solved() && !run_.progress().puzzleSolved) run_.solvePuzzle();
    static constexpr Sound letter[]{Sound::Typewriter};
    if (heard_ && puzzle->writes()) host_.play(letter, soundVolume());
  }
  if (!choice) return Next::Step;
  if (choice == PauseChoice::Quit) {
    pause_.reset();
    showTitle();
    return Next::Frame;
  }
  // The game goes on from the moment between two steps where it stopped.
  elapsed_ = static_cast<u64>(pause_->amount * static_cast<f32>(stepTime));
  pause_.reset();
  if (choice == PauseChoice::Restart) {
    run_.restartMission();
    showCurrent();
    elapsed_ = 0;
  }
  return Next::Frame;
}

GameLoop::Next GameLoop::stepGame() {
  if (!frozen()) stepRoom();
  if (!run_.finished()) return Next::Step;
  showTitle();
  return Next::Frame;
}

void GameLoop::stepRoom() {
  input_.attackPressed = std::exchange(pending_.attackPressed, false);
  input_.secondaryPressed = std::exchange(pending_.secondaryPressed, false);
  input_.secondaryReleased = std::exchange(pending_.secondaryReleased, false);
  input_.executePressed = std::exchange(pending_.executePressed, false);
  input_.lockPressed = std::exchange(pending_.lockPressed, false);
  input_.tap = std::exchange(pending_.tap, std::nullopt);
  const bool reload = run_.step(input_);
  if (heard_) host_.play(run_.sounds(), soundVolume());
  if (!run_.noisy()) host_.stop(Sound::Noise);
  if (!run_.ringing()) host_.stop(Sound::Alarm);
  if (!reload) return;
  showCurrent();
  pending_ = {};
  elapsed_ = 0;
  previous_ = host_.now();
}

std::optional<Music> GameLoop::music() const {
  if (!front_) return run_.music();
  return front_->splash() ? std::nullopt : std::optional(Music::HorseSteppin);
}

f32 GameLoop::musicVolume() const {
  const auto volume = loudness_ * static_cast<f32>(settings_.music) / 100;
  if (front_) return front_->volume() * volume;
  return run_.musicVolume() * (pause_ ? pause_->menu.volume() : 1) * volume;
}

f32 GameLoop::sirenVolume() const {
  return front_ ? 0 : run_.sirenVolume() * (pause_ ? pause_->menu.volume() : 1) * loudness_ * soundVolume();
}

std::string GameLoop::title() const {
  const auto& words = *texts().window;
  const auto& player = run_.player();
  if (front_) return "OpenHotline";
  if (run_.results()) return "OpenHotline — " + words.results;
  auto title = fmt::format("OpenHotline — {}", run_.room().title());
  if (player.dead()) return title + " — " + withKeys(words.retry, settings_, player.hud().pad());
  if (run_.room().id == RoomId::Alley && player.missionDone()) title += " — " + words.alley_cleared;
  if (player.carReady() && player.car().phase == CarPhase::Parked) title += " — " + words.enter_car;
  return title;
}

bool GameLoop::showsSystemCursor() const {
  // Nobody points with the mouse while a gamepad plays, also where it shows no crosshair.
  if (input_.pad && mode() == Mode::Game) return host_.inspector().mouse;
  return host_.inspector().mouse || (pause_ ? !pause_->menu.puzzle() : !showsCrosshair());
}

Frame GameLoop::frame() const {
  if (front_) return {.scene = [this](glm::vec2 visible) { return front_->scene(motion(), visible); }, .step = steps_};
  const auto amount = pause_ ? pause_->amount : frozen() ? 1.0F : motion();
  if (run_.showsScene()) {
    return {.room = &run_.room(), .scene = [this, amount](glm::vec2 visible) { return run_.scene(amount, visible); }, .step = steps_, .pause = pause()};
  }
  return {.walk = run_.view(amount, frozen() ? std::nullopt : look_), .room = &run_.room(), .fade = run_.roomFade(amount), .leaving = run_.leaving(),
          .step = steps_, .cursor = showsCrosshair() ? look_ : std::nullopt, .pause = pause()};
}

}
