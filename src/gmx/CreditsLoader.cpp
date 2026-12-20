#include "CreditsLoader.hpp"
#include "BinaryFile.hpp"
#include "errors/RuntimeError.hpp"

namespace oh::gmx {

creditsdata::CreditsT loadCredits(const std::filesystem::path& root) {
  const auto path = root / "credits.bin";
  const auto bytes = readBinaryFile(path);
  flatbuffers::Verifier verifier(bytes.data(), bytes.size());
  if (!creditsdata::VerifyCreditsBuffer(verifier)) throw RuntimeError("Invalid credits: {}", path.string());
  creditsdata::CreditsT credits;
  creditsdata::GetCredits(bytes.data())->UnPackTo(&credits);
  if (credits.story->pages.empty()) throw RuntimeError("{} has no pages for the end of the story", path.string());
  return credits;
}

}
