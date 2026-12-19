#include "Fonts.hpp"

#include "AssetFiles.hpp"

namespace openhotline::gmx {

Font loadFont(const std::filesystem::path& root, std::string_view name) {
  auto font = readFont(root, name);
  recordAssetFile(font.texture);
  return font;
}

}
