#include "Catalog.hpp"
#include "CreditsLoader.hpp"
#include "GmxResources.hpp"
#include "scene/EndCredits.hpp"

namespace oh {

EndCreditsArt loadEndCreditsArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    return {.topic = gmx::loadFont(root, "fntTopic"), .name = gmx::loadFont(root, "fntCredit"), .list = gmx::loadFont(root, "fntCreditList"),
            .blot = resources.animation("sprSpread", 0), .words = *gmx::loadCredits(root).story};
  }
}

}
