#include "scene/Texts.hpp"

#include "BinaryFile.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/ChapterScreen.hpp"
#include "scene/Mask.hpp"
#include "scene/Results.hpp"

#include <fmt/ranges.h>
#include <types/types.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oh {
namespace {

struct Current {
  const textdata::TextsT* words = nullptr;
  std::string language;
  std::vector<std::string> languages;
};
Current current;

std::vector<std::string> findLanguages(const std::filesystem::path& directory) {
  std::vector<std::string> found;
  for (const auto& file : std::filesystem::directory_iterator(directory)) {
    if (file.path().extension() == ".text") found.push_back(file.path().stem().string());
  }
  std::ranges::sort(found);
  return found;
}

// The schema requires every field, but a list can still have a wrong length.
void checkLists(const textdata::TextsT& words, const std::filesystem::path& path) {
  const auto expect = [&](std::string_view list, usize actual, usize expected) {
    if (actual != expected) throw RuntimeError("{} has {} {} instead of {}", path.string(), actual, list, expected);
  };
  expect("chapters", words.chapters.size(), chapterCount);
  expect("masks", words.masks.size(), static_cast<usize>(maskCount));
  expect("weapons", words.weapons.size(), static_cast<usize>(weaponLimit));
  expect("names of controls", words.controls->names.size(), controlCount);
  expect("months", words.rewind->months.size(), 3);
  expect("endings", words.rewind->endings.size(), 4);
  expect("questions", words.interrogation->questions.size(), 10);
  if (words.tips.empty() || words.part_one.empty()) throw RuntimeError("{} has no tips or no words for the first part", path.string());
}

std::unique_ptr<const textdata::TextsT> readTexts(const std::filesystem::path& path) {
  const auto bytes = gmx::readBinaryFile(path);
  flatbuffers::Verifier verifier(bytes.data(), bytes.size());
  if (!textdata::VerifyTextsBuffer(verifier)) throw RuntimeError("Invalid texts: {}", path.string());
  auto words = textdata::UnPackTexts(bytes.data());
  checkLists(*words, path);
  return words;
}

}

const textdata::TextsT& texts() {
  if (!current.words) throw RuntimeError("The words of the game are not loaded");
  return *current.words;
}

std::string_view language() {
  return current.language;
}

std::span<const std::string> languages() {
  return current.languages;
}

std::string_view supportedLanguage(std::span<const std::string> preferred) {
  for (const std::string_view name : preferred) {
    const auto code = name.substr(0, name.find_first_of("-_"));
    if (const auto found = std::ranges::find(current.languages, code); found != current.languages.end()) return *found;
  }
  return "en";
}

void loadTexts(const std::filesystem::path& root, std::string_view language) {
  // The old language stays in memory, because the screens keep views of its words.
  static std::map<std::filesystem::path, std::unique_ptr<const textdata::TextsT>> opened;
  auto known = findLanguages(root / "text");
  if (!std::ranges::contains(known, language)) throw RuntimeError("There is no language {}. The game has: {}", language, fmt::join(known, ", "));
  const auto path = root / "text" / fmt::format("{}.text", language);
  auto& words = opened[path];
  if (!words) words = readTexts(path);
  current = {words.get(), std::string(language), std::move(known)};
}

}
