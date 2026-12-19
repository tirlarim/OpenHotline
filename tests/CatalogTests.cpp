#include "TestSupport.hpp"

#include "errors/RuntimeError.hpp"
#include "gmx/AssetFiles.hpp"
#include "gmx/Catalog.hpp"
#include "gmx/SoundSources.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/Results.hpp"

namespace openhotline::test {
namespace {

#ifdef OPENHOTLINE_TEST_PACKED_ROOMS
const std::filesystem::path packedRoot = std::filesystem::path(OPENHOTLINE_TEST_PACKED_ROOMS).parent_path();

// The same file in the bundle and in the GMX checkout.
std::filesystem::path unpacked(const std::filesystem::path& file, const std::filesystem::path& root) {
  auto original = root / file.lexically_relative(packedRoot);
  if (original.extension() == ".ktx2") original.replace_extension(".png");
  return original;
}

TEST_F(MetroTest, CatalogHasTheDefinitionsOfTheGmxFiles) {
  const auto root = rooms.parent_path();
  gmx::AssetFiles assets;
  for (const auto id : walkRooms) loadWalkRoom(roomPath(rooms, id));
  loadFrontEndArt(rooms);
  loadResultsArt(rooms);
  loadGmxSounds(rooms);
  const auto* const catalog = gmx::Catalog::of(packedRoot);
  ASSERT_TRUE(catalog);
  const auto& [objects, sprites, backgrounds, fonts, sounds] = assets.definitions;
  EXPECT_FALSE(objects.empty() || sprites.empty() || backgrounds.empty() || fonts.empty() || sounds.empty());

  for (const auto& [name, object] : objects) {
    SCOPED_TRACE(name);
    const auto packed = catalog->object(name);
    EXPECT_EQ(packed.sprite, object.sprite);
    EXPECT_EQ(packed.mask, object.mask);
    EXPECT_EQ(packed.parent, object.parent);
    EXPECT_EQ(packed.depth, object.depth);
    EXPECT_EQ(packed.visible, object.visible);
    EXPECT_EQ(packed.solid, object.solid);
  }
  for (const auto& [name, sprite] : sprites) {
    SCOPED_TRACE(name);
    const auto packed = catalog->sprite(name);
    EXPECT_EQ(packed.source.width, sprite.source.width);
    EXPECT_EQ(packed.source.height, sprite.source.height);
    EXPECT_EQ(packed.origin, sprite.origin);
    EXPECT_EQ(packed.mask.left, sprite.mask.left);
    EXPECT_EQ(packed.mask.bottom, sprite.mask.bottom);
    ASSERT_EQ(packed.frames.size(), sprite.frames.size());
    for (usize frame = 0; frame < sprite.frames.size(); ++frame) EXPECT_EQ(unpacked(packed.frames[frame], root), sprite.frames[frame]);
  }
  for (const auto& [name, texture] : backgrounds) EXPECT_EQ(unpacked(catalog->background(name), root), texture);
  for (const auto& [name, font] : fonts) {
    SCOPED_TRACE(name);
    const auto packed = catalog->font(name);
    EXPECT_EQ(unpacked(packed.texture, root), font.texture);
    ASSERT_EQ(packed.glyphs.size(), font.glyphs.size());
    for (const auto& [character, glyph] : font.glyphs) {
      EXPECT_EQ(packed.glyphs.at(character).source.x, glyph.source.x);
      EXPECT_EQ(packed.glyphs.at(character).advance, glyph.advance);
    }
  }
  for (const auto& [name, sound] : sounds) {
    EXPECT_EQ(unpacked(catalog->sound(name).file, root), sound.file);
    EXPECT_EQ(catalog->sound(name).volume, sound.volume);
  }
  EXPECT_THROW(catalog->object("objMissing"), RuntimeError);
}

TEST(CatalogTest, BundleHasNoGmxFiles) {
  for (const auto& entry : std::filesystem::recursive_directory_iterator(packedRoot)) EXPECT_NE(entry.path().extension(), ".gmx");
}
#endif

}
}
