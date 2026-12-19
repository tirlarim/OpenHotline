#include "TestSupport.hpp"

#include "catalog_generated.h"
#include "errors/RuntimeError.hpp"
#include "gmx/BinaryFile.hpp"
#include "gmx/Catalog.hpp"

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

// The names come from the catalog, because an edited room can need other objects than the GMX room.
TEST_F(MetroTest, CatalogHasTheDefinitionsOfTheGmxFiles) {
  const auto root = rooms.parent_path();
  const auto* const catalog = gmx::Catalog::of(packedRoot);
  ASSERT_TRUE(catalog);
  const auto bytes = gmx::readBinaryFile(packedRoot / gmx::Catalog::fileName);
  const auto& names = *catalogdata::GetCatalog(bytes.data());
  EXPECT_GT(names.objects()->size(), 0U);

  for (const auto* entry : *names.objects()) {
    const auto name = entry->name()->string_view();
    SCOPED_TRACE(std::string(name));
    const auto packed = catalog->object(name);
    const auto object = gmx::readObject(root, name);
    EXPECT_EQ(packed.sprite, object.sprite);
    EXPECT_EQ(packed.mask, object.mask);
    EXPECT_EQ(packed.parent, object.parent);
    EXPECT_EQ(packed.depth, object.depth);
    EXPECT_EQ(packed.visible, object.visible);
    EXPECT_EQ(packed.solid, object.solid);
  }
  for (const auto* entry : *names.sprites()) {
    const auto name = entry->name()->string_view();
    SCOPED_TRACE(std::string(name));
    const auto packed = catalog->sprite(name);
    const auto sprite = gmx::readSprite(root, name);
    EXPECT_EQ(packed.source.width, sprite.source.width);
    EXPECT_EQ(packed.source.height, sprite.source.height);
    EXPECT_EQ(packed.origin, sprite.origin);
    EXPECT_EQ(packed.mask.left, sprite.mask.left);
    EXPECT_EQ(packed.mask.bottom, sprite.mask.bottom);
    ASSERT_EQ(packed.frames.size(), sprite.frames.size());
    for (usize frame = 0; frame < sprite.frames.size(); ++frame) EXPECT_EQ(unpacked(packed.frames[frame], root), sprite.frames[frame]);
  }
  for (const auto* entry : *names.backgrounds()) {
    const auto name = entry->name()->string_view();
    EXPECT_EQ(unpacked(catalog->background(name), root), gmx::readBackground(root, name));
  }
  for (const auto* entry : *names.fonts()) {
    const auto name = entry->name()->string_view();
    SCOPED_TRACE(std::string(name));
    const auto packed = catalog->font(name);
    const auto font = gmx::loadFont(root, name);
    EXPECT_EQ(unpacked(packed.texture, root), font.texture);
    ASSERT_EQ(packed.glyphs.size(), font.glyphs.size());
    for (const auto& [character, glyph] : font.glyphs) {
      EXPECT_EQ(packed.glyphs.at(character).source.x, glyph.source.x);
      EXPECT_EQ(packed.glyphs.at(character).advance, glyph.advance);
    }
  }
  for (const auto* entry : *names.sounds()) {
    const auto name = entry->name()->string_view();
    const auto sound = gmx::readSound(root, name);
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
