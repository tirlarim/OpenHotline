#include "Storage.hpp"
#include "errors/RuntimeError.hpp"
#include "gmx/BinaryFile.hpp"
#include "progress_generated.h"
#include "settings_generated.h"
#include "window_generated.h"
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_keyboard.h>
#include <flatbuffers/idl.h>
#include <logger/Logger.hpp>
#include <algorithm>
#include <concepts>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace oh {
namespace {

constexpr i32 formatVersion = 1;

// What flatc generates for a root table with an embedded schema.
template<typename T>
concept SavedData = std::derived_from<T, flatbuffers::NativeTable> && requires { typename T::TableType::BinarySchema; };

template<SavedData Data>
std::unique_ptr<flatbuffers::Parser> parserOf() {
  flatbuffers::IDLOptions options;
  options.strict_json = true;
  options.output_default_scalars_in_json = true;
  // A newer version of the game may have saved more.
  options.skip_unexpected_fields_in_json = true;
  auto parser = std::make_unique<flatbuffers::Parser>(options);
  using Schema = Data::TableType::BinarySchema;
  if (!parser->Deserialize(Schema::data(), Schema::size())) throw RuntimeError("The game has a damaged schema for its saved files");
  return parser;
}

template<SavedData Data>
Data parse(const std::filesystem::path& path) {
  const auto bytes = gmx::readBinaryFile(path);
  const std::string text(bytes.begin(), bytes.end());
  const auto parser = parserOf<Data>();
  if (!parser->ParseJson(text.c_str())) throw RuntimeError("Invalid file {}: {}", path.string(), parser->error_);
  Data data;
  flatbuffers::GetRoot<typename Data::TableType>(parser->builder_.GetBufferPointer())->UnPackTo(&data);
  return data;
}

template<SavedData Data>
Data load(const std::filesystem::path& path) {
  if (!std::filesystem::exists(path)) return {};
  try {
    return parse<Data>(path);
  } catch (const RuntimeError& error) {
    auto aside = path;
    aside.replace_extension(".damaged.json");
    std::filesystem::rename(path, aside);
    Logger::warning("{}. The game starts without it and keeps it as {}", error.what(), aside.string());
    return {};
  }
}

template<SavedData Data>
void write(const std::filesystem::path& path, const Data& data) {
  flatbuffers::FlatBufferBuilder builder;
  builder.Finish(Data::TableType::Pack(builder, &data));
  std::string text;
  if (const char* error = flatbuffers::GenText(*parserOf<Data>(), builder.GetBufferPointer(), &text)) {
    throw RuntimeError("Could not describe {}: {}", path.string(), error);
  }
  // A crash leaves either the old file or the new one, never a half.
  auto draft = path;
  draft += ".new";
  gmx::writeBinaryFile(draft, {reinterpret_cast<const u8*>(text.data()), text.size()});
  std::filesystem::rename(draft, path);
}

template<SavedData Data>
void saveOrWarn(const std::filesystem::path& path, const Data& data) {
  try {
    write(path, data);
  } catch (const std::exception& error) {
    Logger::warning("Could not save the game: {}", error.what());
  }
}

std::optional<i32> maskNumber(std::string_view name) {
  const auto found = std::ranges::find(maskNames, name);
  if (found == maskNames.end()) return {};
  return static_cast<i32>(found - maskNames.begin());
}

ChapterRecord* recordOf(GameProgress& progress, std::string_view name) {
  for (usize index = 0; index < playableChapters; ++index) {
    if (chapterInfo(static_cast<Chapter>(index)).name == name) return &progress.chapters[index];
  }
  return nullptr;
}

// In the order of Control.
constexpr std::array keyFields{&savedata::KeysT::up, &savedata::KeysT::left, &savedata::KeysT::down, &savedata::KeysT::right,
                               &savedata::KeysT::look, &savedata::KeysT::execute, &savedata::KeysT::lock, &savedata::KeysT::restart};
static_assert(keyFields.size() == controlCount);

// In the order of PadAction.
constexpr std::array buttonFields{&savedata::PadButtonsT::attack, &savedata::PadButtonsT::take, &savedata::PadButtonsT::finish,
                                  &savedata::PadButtonsT::look, &savedata::PadButtonsT::lock};
static_assert(buttonFields.size() == padActionCount);

GunFire gunFireOf(savedata::GunFire saved) {
  switch (saved) {
    case savedata::GunFire::OnRelease: return GunFire::OnRelease;
    case savedata::GunFire::OnTouch: return GunFire::OnTouch;
    case savedata::GunFire::AtRim: return GunFire::AtRim;
  }
  return Settings{}.gunFire;
}

savedata::GunFire saved(GunFire fire) {
  switch (fire) {
    case GunFire::OnRelease: return savedata::GunFire::OnRelease;
    case GunFire::OnTouch: return savedata::GunFire::OnTouch;
    case GunFire::AtRim: return savedata::GunFire::AtRim;
    case GunFire::Count: break;
  }
  return savedata::GunFire::OnRelease;
}

}

bool isShift(i32 code) { return code == SDL_SCANCODE_LSHIFT || code == SDL_SCANCODE_RSHIFT; }

Key keyFor(i32 code) {
  return {code, isShift(code) ? "Shift" : SDL_GetScancodeName(static_cast<SDL_Scancode>(code))};
}

std::optional<std::array<Key, controlCount>> keysFor(const std::array<i32, controlCount>& codes) {
  std::array<Key, controlCount> keys;
  std::ranges::transform(codes, keys.begin(), keyFor);
  const auto usable = [&](const Key& key) { return Settings::bindable(key) && std::ranges::count(codes, key.code) == 1; };
  if (!std::ranges::all_of(keys, usable)) return {};
  return keys;
}

Storage::Storage(std::filesystem::path directory)
    : settings_(directory / "settings.json"), progress_(directory / "progress.json"), window_(directory / "window.json") {}

bool Storage::hasSettings() const { return std::filesystem::exists(settings_); }
bool Storage::hasProgress() const { return std::filesystem::exists(progress_); }
bool Storage::hasWindow() const { return std::filesystem::exists(window_); }

Settings Storage::loadSettings() const {
  const auto saved = load<savedata::SettingsT>(settings_);
  Settings settings;
  settings.music = std::clamp(saved.music.value_or(settings.music), 0, 100);
  settings.sound = std::clamp(saved.sound.value_or(settings.sound), 0, 100);
  settings.backgroundSound = saved.background_sound.value_or(settings.backgroundSound);
  settings.skipBossTalk = saved.skip_boss_talk.value_or(settings.skipBossTalk);
  if (saved.gun_fire) settings.gunFire = gunFireOf(*saved.gun_fire);
  settings.language = saved.language;
  if (saved.pad_buttons) {
    auto buttons = settings.buttons;
    for (usize index = 0; index < padActionCount; ++index) {
      if (const auto button = (*saved.pad_buttons).*buttonFields[index]) buttons[index] = static_cast<PadInput>(*button);
    }
    // A button for two actions, or one that this game does not know, would leave an action without one.
    const auto usable = [&](PadInput input) { return input < PadInput::Count && std::ranges::count(buttons, input) == 1; };
    if (std::ranges::all_of(buttons, usable)) settings.buttons = buttons;
  }
  if (!saved.keys) return settings;
  std::array<i32, controlCount> codes{};
  for (usize index = 0; index < controlCount; ++index) codes[index] = ((*saved.keys).*keyFields[index]).value_or(settings.keys[index].code);
  // Unusable keys could leave a control without one.
  if (auto keys = keysFor(codes)) settings.keys = *std::move(keys);
  return settings;
}

GameProgress Storage::loadProgress() const {
  const auto saved = load<savedata::ProgressT>(progress_);
  GameProgress progress{.totalScore = std::clamp<i64>(saved.total_score, 0, std::numeric_limits<i64>::max() / 2),
                        .weapons = std::clamp(saved.weapons, 0, weaponLimit),
                        .mask = maskNumber(saved.mask).value_or(richardMask),
                        .puzzleSolved = saved.puzzle_solved};
  for (const auto& record : saved.chapters) {
    auto* const known = recordOf(progress, record->chapter);
    if (known) *known = {std::max(0, record->high_score), std::clamp(record->best_grade, 0, 15), record->cleared};
    else Logger::warning("The saved progress has an unknown chapter: {}", record->chapter);
  }
  for (const auto& name : saved.masks) {
    if (const auto mask = maskNumber(name)) progress.masks.set(static_cast<usize>(*mask));
    else Logger::warning("The saved progress has an unknown mask: {}", name);
  }
  for (const usize letter : saved.letters) {
    if (letter < letterCount) progress.letters.set(letter);
  }
  return progress;
}

WindowPlace Storage::loadWindow() const {
  const auto saved = load<savedata::WindowT>(window_);
  WindowPlace window;
  window.fullScreen = saved.full_screen.value_or(window.fullScreen);
  if (saved.width && saved.height && *saved.width > 0 && *saved.height > 0) window.size = std::pair(*saved.width, *saved.height);
  if (saved.x && saved.y) window.position = std::pair(*saved.x, *saved.y);
  return window;
}

void Storage::save(const WindowPlace& window) const {
  savedata::WindowT saved;
  saved.version = formatVersion;
  saved.full_screen = window.fullScreen;
  if (window.size) std::tie(saved.width, saved.height) = *window.size;
  if (window.position) std::tie(saved.x, saved.y) = *window.position;
  saveOrWarn(window_, saved);
}

void Storage::save(const Settings& settings) const {
  savedata::SettingsT saved;
  saved.version = formatVersion;
  saved.music = settings.music;
  saved.sound = settings.sound;
  saved.background_sound = settings.backgroundSound;
  saved.skip_boss_talk = settings.skipBossTalk;
  saved.gun_fire = oh::saved(settings.gunFire);
  saved.language = settings.language;
  saved.keys = std::make_unique<savedata::KeysT>();
  for (usize index = 0; index < controlCount; ++index) (*saved.keys).*keyFields[index] = settings.keys[index].code;
  saved.pad_buttons = std::make_unique<savedata::PadButtonsT>();
  for (usize index = 0; index < padActionCount; ++index) {
    (*saved.pad_buttons).*buttonFields[index] = static_cast<savedata::PadInput>(settings.buttons[index]);
  }
  saveOrWarn(settings_, saved);
}

void Storage::save(const GameProgress& progress) const {
  savedata::ProgressT saved;
  saved.version = formatVersion;
  saved.total_score = progress.totalScore;
  saved.weapons = progress.weapons;
  for (usize index = 0; index < playableChapters; ++index) {
    const auto& record = progress.chapters[index];
    auto& row = *saved.chapters.emplace_back(std::make_unique<savedata::ChapterRecordT>());
    row.chapter = chapterInfo(static_cast<Chapter>(index)).name;
    row.high_score = record.highScore;
    row.best_grade = record.bestGrade;
    row.cleared = record.cleared;
  }
  for (usize mask = 0; mask < maskNames.size(); ++mask) {
    if (progress.masks.test(mask)) saved.masks.emplace_back(maskNames[mask]);
  }
  saved.mask = maskNames.at(static_cast<usize>(progress.mask));
  for (usize letter = 0; letter < letterCount; ++letter) {
    if (progress.letters.test(letter)) saved.letters.push_back(static_cast<u8>(letter));
  }
  saved.puzzle_solved = progress.puzzleSolved;
  saveOrWarn(progress_, saved);
}

std::filesystem::path saveDirectory() {
  const std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath("", "OpenHotline"), SDL_free);
  if (!path) throw RuntimeError("There is no directory for the saved files: {}", SDL_GetError());
  return path.get();
}

}
