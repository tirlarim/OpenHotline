#include "BinaryFile.hpp"
#include "Catalog.hpp"
#include "GmxResources.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/EndCredits.hpp"

namespace oh {
namespace {

creditsdata::StoryT readCredits(const std::filesystem::path& path) {
  const auto bytes = gmx::readBinaryFile(path);
  flatbuffers::Verifier verifier(bytes.data(), bytes.size());
  if (!creditsdata::VerifyCreditsBuffer(verifier)) throw RuntimeError("Invalid credits: {}", path.string());
  creditsdata::StoryT words;
  creditsdata::GetCredits(bytes.data())->story()->UnPackTo(&words);
  if (words.pages.empty()) throw RuntimeError("{} has no pages", path.string());
  return words;
}

}

EndCreditsArt loadEndCreditsArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    return {.topic = gmx::loadFont(root, "fntTopic"), .name = gmx::loadFont(root, "fntCredit"), .list = gmx::loadFont(root, "fntCreditList"),
            .blot = resources.animation("sprSpread", 0), .words = readCredits(root / "credits.bin")};
  }
}

}
