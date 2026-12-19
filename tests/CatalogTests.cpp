#include "TestSupport.hpp"

#include "catalog_generated.h"
#include "gmx/AtlasIndex.hpp"
#include "gmx/BinaryFile.hpp"
#include "gmx/Catalog.hpp"
#include "gmx/RoomFile.hpp"
#include "gmx/SoundSources.hpp"

namespace openhotline::test {
namespace {

class CatalogTest : public MetroTest {
protected:
  const std::filesystem::path root = rooms.parent_path();
};

TEST_F(CatalogTest, KeepsTheFieldsOfTheJsonFiles) {
  const auto& catalog = gmx::Catalog::of(root);
  const auto token = catalog.sprite("sprToken");
  EXPECT_EQ(token.source.width, 5);
  EXPECT_EQ(token.origin, glm::vec2(2, 2));
  EXPECT_EQ(token.mask.left, -1);
  EXPECT_EQ(token.mask.right, 2);
  ASSERT_GT(token.frames.size(), 1U);
  EXPECT_EQ(token.frames[1], "sprToken_1");

  const auto machine = catalog.object("objAnsweringMachine");
  EXPECT_EQ(machine.sprite, "sprDrawersH24Phone");
  EXPECT_EQ(machine.mask, "sprDrawerMask");
  EXPECT_EQ(machine.parent, "objFurniture");
  EXPECT_TRUE(machine.visible && machine.solid);

  const auto font = catalog.font("fntMenu");
  EXPECT_EQ(font.glyphs.size(), 96U);
  EXPECT_EQ(font.glyphs.at('0').source.x, 42);
  EXPECT_EQ(font.glyphs.at('0').advance, 16);
  EXPECT_FLOAT_EQ(catalog.sound("sndPhone").volume, catalogdata::GetCatalog(gmx::readBinaryFile(root / "sounds.bin").data())
                                                         ->sounds()->LookupByKey("sndPhone")->volume());
}

// Every name in the JSON files must lead to another entry or to a file.
TEST_F(CatalogTest, HasEverythingThatItNames) {
  const auto& catalog = gmx::Catalog::of(root);
  const auto& atlas = gmx::AtlasIndex::of(root);
  const auto sprites = gmx::readBinaryFile(root / "sprites.bin");
  for (const auto* entry : *catalogdata::GetCatalog(sprites.data())->sprites()) {
    for (const auto& frame : catalog.sprite(entry->name()->string_view()).frames) EXPECT_TRUE(atlas.contains(frame)) << frame;
  }
  const auto fonts = gmx::readBinaryFile(root / "fonts.bin");
  for (const auto* entry : *catalogdata::GetCatalog(fonts.data())->fonts()) EXPECT_TRUE(atlas.contains(entry->name()->string_view()));
  const auto objects = gmx::readBinaryFile(root / "objects.bin");
  for (const auto* entry : *catalogdata::GetCatalog(objects.data())->objects()) {
    SCOPED_TRACE(entry->name()->str());
    const auto object = catalog.object(entry->name()->string_view());
    if (!object.parent.empty()) EXPECT_NO_THROW(catalog.object(object.parent));
    if (!object.sprite.empty()) EXPECT_NO_THROW(catalog.sprite(object.sprite));
    if (!object.mask.empty()) EXPECT_NO_THROW(catalog.sprite(object.mask));
  }
  for (const auto& sound : loadGmxSounds(rooms)) EXPECT_TRUE(std::filesystem::is_regular_file(sound.file)) << sound.file;
  for (const auto& track : findGmxMusic(rooms)) EXPECT_TRUE(std::filesystem::is_regular_file(track)) << track;
  for (const auto& path : std::filesystem::directory_iterator(rooms)) {
    SCOPED_TRACE(path.path().filename().string());
    const gmx::RoomFile room(path.path());
    for (const auto* placement : *room.data().objects()) {
      EXPECT_NO_THROW(catalog.object(placement->object()->string_view()));
      if (placement->sprite()) EXPECT_NO_THROW(catalog.sprite(placement->sprite()->string_view()));
    }
    for (const auto* layer : *room.data().tile_layers()) {
      EXPECT_TRUE(atlas.contains(layer->tileset()->string_view()));
    }
  }
}

TEST_F(CatalogTest, RejectsUnknownNames) {
  EXPECT_THROW(gmx::Catalog::of(root).object("objMissing"), RuntimeError);
  EXPECT_THROW(gmx::Catalog::of(root).sprite("sprMissing"), RuntimeError);
}

}
}
