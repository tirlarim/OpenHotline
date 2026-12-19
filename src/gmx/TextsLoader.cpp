#include "scene/Texts.hpp"

#include "BinaryFile.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/ChapterScreen.hpp"
#include "scene/Mask.hpp"
#include "scene/Results.hpp"

#include <types/types.h>

#include <map>
#include <memory>

namespace openhotline {
namespace {

const textdata::TextsT* current = nullptr;

// The schema requires every field, but a list can still have a wrong length.
void checkLists(const textdata::TextsT& words, const std::filesystem::path& path) {
  const auto expect = [&](std::string_view list, usize actual, usize expected) {
    if (actual != expected) throw RuntimeError("{} has {} {} instead of {}", path.string(), actual, list, expected);
  };
  expect("chapters", words.chapters.size(), chapterCount);
  expect("masks", words.masks.size(), static_cast<usize>(maskCount));
  expect("weapons", words.weapons.size(), static_cast<usize>(weaponLimit));
  expect("names of controls", words.controls->names.size(), controlCount);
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
  if (!current) throw RuntimeError("The words of the game are not loaded");
  return *current;
}

void loadTexts(const std::filesystem::path& root, std::string_view language) {
  // The old language stays in memory, because the screens keep views of its words.
  static std::map<std::filesystem::path, std::unique_ptr<const textdata::TextsT>> opened;
  const auto path = root / "text" / fmt::format("{}.text", language);
  auto& words = opened[path];
  if (!words) words = readTexts(path);
  current = words.get();
}

}
