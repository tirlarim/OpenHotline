#include "TestSupport.hpp"
#include "catalog_generated.h"
#include "gmx/AtlasIndex.hpp"
#include "gmx/BinaryFile.hpp"
#include "gmx/Catalog.hpp"
#include "gmx/MaskShape.hpp"
#include "gmx/RoomFile.hpp"
#include "gmx/SoundSources.hpp"

namespace oh::test {
namespace {

class CatalogTest : public GameTest {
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
// A picture drawn with text, one character for each pixel: '#' is opaque.
class Picture {
public:
  explicit Picture(std::vector<std::string_view> rows) : rows_(std::move(rows)) {}

  PixelRect bounds() const { return {0, 0, static_cast<i32>(rows_.front().size()), static_cast<i32>(rows_.size())}; }
  bool operator()(i32 x, i32 y) const { return rows_[static_cast<usize>(y)][static_cast<usize>(x)] == '#'; }

private:
  std::vector<std::string_view> rows_;
};

TEST(MaskShapeTest, FullMaskNeedsNoShape) {
  const Picture full({"######", "######", "######", "######"});
  EXPECT_TRUE(gmx::maskShape(full.bounds(), full).empty());
}

TEST(MaskShapeTest, CornerCouchLeavesItsNotchOpen) {
  const Picture couch({"####........", "####........", "####........", "####........", "####........", "####........", "####........",
                       "####........", "############", "############", "############", "############"});
  EXPECT_EQ(gmx::maskShape(couch.bounds(), couch), (std::vector<PixelRect>{{0, 0, 4, 8}, {0, 8, 12, 4}}));
}

TEST(MaskShapeTest, SmallNotchesGapsAndHolesAreFilled) {
  // A notch three pixels wide, a gap of one pixel between two parts, and a hole that opens to no side.
  const Picture table({"#####...######", "#####...######", "#####...######", "##############", "#####.########", "#####.###..###",
                       "#####.###..###", "#####.########"});
  EXPECT_TRUE(gmx::maskShape(table.bounds(), table).empty());
}

TEST(MaskShapeTest, WiresAreLeftOut) {
  // A wire of two pixels runs from the machine along an empty place, which stays open.
  const Picture machine({"################", "##..............", "##..............", "##..............", "##..............",
                         "##..............", "##..............", "##..............", "##..............", "########........",
                         "########........", "########........", "########........", "########........", "########........",
                         "########........"});
  EXPECT_EQ(gmx::maskShape(machine.bounds(), machine), (std::vector<PixelRect>{{0, 9, 8, 7}}));
}

TEST(MaskShapeTest, SteadyBoxLeavesOutTheSparks) {
  const Picture embers({"#.........#", "...........", "..######...", "..######...", "..######...", "..######...", "...........", ".......#..."});
  EXPECT_EQ(gmx::steadyBox(embers.bounds(), embers), (PixelRect{2, 2, 6, 4}));
}

TEST(MaskShapeTest, StraySpecksAreLeftOut) {
  const Picture speck({"######..........", "######..........", "######..........", "######..........", "######..........",
                       "######..........", "######..........", "######......#..."});
  EXPECT_EQ(gmx::maskShape(speck.bounds(), speck), (std::vector<PixelRect>{{0, 0, 6, 8}}));
}

TEST(MaskShapeTest, RowsThatDifferByThreePixelsAreOneBox) {
  const Picture round({"...####...", ".########.", "##########", "##########", ".########.", "...####..."});
  EXPECT_EQ(gmx::maskShape(round.bounds(), round), (std::vector<PixelRect>{}));
}

TEST_F(CatalogTest, PackedSpritesHaveTheShapesOfTheirPreciseMasks) {
  const auto& catalog = gmx::Catalog::of(root);
  // The leather couch of the mob houses goes around a corner.
  const auto couch = catalog.sprite("sprLeatherCouch");
  ASSERT_EQ(couch.shapes.size(), 1U);
  EXPECT_EQ(couch.shapes.front(), (std::vector<CollisionBox>{{-24, -32, 0, 8}, {-24, 8, 15, 32}}));
  // A wall is as large as its mask.
  EXPECT_TRUE(catalog.sprite("sprWallHeavyV").shapes.empty());
  // The fire of the burning trash can flickers, so it collides with the can and what burns in every frame.
  const auto fire = catalog.sprite("sprBurningTrashcan");
  ASSERT_TRUE(fire.steady && !fire.steady->empty());
  // The sparks above it fly in single frames.
  for (const auto& box : *fire.steady) EXPECT_GT(box.top, fire.mask.top + 4);
}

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
