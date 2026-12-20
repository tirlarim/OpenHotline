#include "AtlasIndex.hpp"
#include "BinaryFile.hpp"
#include "DataChecks.hpp"
#include "errors/RuntimeError.hpp"
#include <map>
#include <memory>

namespace oh::gmx {

AtlasIndex::AtlasIndex(const std::filesystem::path& root) {
  const auto path = root / "atlas.bin";
  const auto bytes = readBinaryFile(path);
  const auto& images = *checkedAtlas(bytes, path).images();
  images_.reserve(images.size());
  for (const auto* image : images) {
    const auto& place = *image->place();
    images_.emplace(image->name()->string_view(),
                    AtlasImage{image->layer(), {place.x(), place.y(), place.width(), place.height()},
                               {image->offset()->x(), image->offset()->y()}, {image->size()->x(), image->size()->y()}});
  }
}

void AtlasIndex::expectInside(glm::ivec2 page, u32 layers) const {
  for (const auto& [name, image] : images_) {
    const auto& place = image.place;
    if (image.layer >= layers || place.x + place.width > page.x || place.y + place.height > page.y) throw RuntimeError("The image {} lies outside of the atlas", name);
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
