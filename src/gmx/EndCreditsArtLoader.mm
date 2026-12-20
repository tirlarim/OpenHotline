#include "Catalog.hpp"
#include "GmxResources.hpp"

#include "scene/EndCredits.hpp"

namespace openhotline {

EndCreditsArt loadEndCreditsArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    return {gmx::loadFont(root, "fntTopic"), gmx::loadFont(root, "fntCredit"), gmx::loadFont(root, "fntCreditList"), resources.animation("sprSpread", 0)};
  }
}

}
