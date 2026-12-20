#include "AtlasIndex.hpp"

#include "BinaryFile.hpp"
#include "atlas_generated.h"
#include "errors/RuntimeError.hpp"

#include <map>
#include <memory>

namespace oh::gmx {

AtlasIndex::AtlasIndex(const std::filesystem::path& root) {
  const auto bytes = readBinaryFile(root / "atlas.bin");
  flatbuffers::Verifier verifier(bytes.data(), bytes.size());
  if (!atlasdata::VerifyAtlasBuffer(verifier)) throw RuntimeError("Invalid atlas index in {}", root.string());
  const auto& images = *atlasdata::GetAtlas(bytes.data())->images();
  images_.reserve(images.size());
  for (const auto* image : images) {
    const auto& place = *image->place();
    images_.emplace(image->name()->string_view(),
                    AtlasImage{image->layer(), {place.x(), place.y(), place.width(), place.height()},
                               {image->offset()->x(), image->offset()->y()}, {image->size()->x(), image->size()->y()}});
  }
}

const AtlasIndex& AtlasIndex::of(const std::filesystem::path& root) {
  static std::map<std::filesystem::path, std::unique_ptr<const AtlasIndex>> opened;
  auto& index = opened[root];
  if (!index) index.reset(new AtlasIndex(root));
  return *index;
}

const AtlasImage& AtlasIndex::image(const std::filesystem::path& name) const {
  const auto found = images_.find(name.native());
  if (found == images_.end()) throw RuntimeError("The atlas has no image {}", name.string());
  return found->second;
}

CollisionBox opaqueBounds(const AtlasIndex& atlas, const SpriteDraw& frame) {
  // The atlas leaves out the transparent edges.
  const auto& image = atlas.image(frame.texture);
  const auto corner = glm::vec2(image.offset) - frame.origin;
  return {corner.x, corner.y, corner.x + static_cast<f32>(image.place.width), corner.y + static_cast<f32>(image.place.height)};
}

}
