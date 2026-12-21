#include "TestSupport.hpp"
#include "gmx/AtlasIndex.hpp"
#include "gmx/BinaryFile.hpp"
#include "gmx/DataChecks.hpp"
#include "render/KtxFile.hpp"
#include <concepts>
#include <limits>
#include <random>

namespace oh::test {
namespace {

constexpr auto nan = std::numeric_limits<f32>::quiet_NaN();
constexpr auto infinity = std::numeric_limits<f32>::infinity();

// The tests damage copies of the real files. Nothing here loads such a file into the game.
class DataCheckTest : public GameTest {
protected:
  const std::filesystem::path root = rooms.parent_path();

  std::vector<u8> bytes(std::string_view file) const { return gmx::readBinaryFile(root / file); }

  static std::vector<u8> pack(const catalogdata::CatalogT& catalog) {
    flatbuffers::FlatBufferBuilder builder;
    catalogdata::FinishCatalogBuffer(builder, catalogdata::Catalog::Pack(builder, &catalog));
    return {builder.GetBufferPointer(), builder.GetBufferPointer() + builder.GetSize()};
  }
  static std::vector<u8> pack(const atlasdata::AtlasT& atlas) {
    flatbuffers::FlatBufferBuilder builder;
    atlasdata::FinishAtlasBuffer(builder, atlasdata::Atlas::Pack(builder, &atlas));
    return {builder.GetBufferPointer(), builder.GetBufferPointer() + builder.GetSize()};
  }
  static std::vector<u8> pack(const roomdata::RoomT& room) {
    flatbuffers::FlatBufferBuilder builder;
    roomdata::FinishRoomBuffer(builder, roomdata::Room::Pack(builder, &room));
    return {builder.GetBufferPointer(), builder.GetBufferPointer() + builder.GetSize()};
  }

  // Both expect that the file is right before the change and wrong after it.
  template<std::invocable<catalogdata::CatalogT&> Change>
  void rejectCatalog(std::string_view file, std::string_view what, Change change) const {
    SCOPED_TRACE(what);
    catalogdata::CatalogT catalog;
    gmx::checkedCatalog(bytes(file), file).UnPackTo(&catalog);
    EXPECT_NO_THROW(gmx::checkedCatalog(pack(catalog), file));
    change(catalog);
    EXPECT_THROW(gmx::checkedCatalog(pack(catalog), file), RuntimeError);
  }
  template<std::invocable<roomdata::RoomT&> Change>
  void rejectRoom(std::string_view what, Change change) const {
    SCOPED_TRACE(what);
    roomdata::RoomT room;
    gmx::checkedRoom(bytes("rooms/rmAlley.room"), "alley").UnPackTo(&room);
    EXPECT_NO_THROW(gmx::checkedRoom(pack(room), "alley"));
    change(room);
    EXPECT_THROW(gmx::checkedRoom(pack(room), "alley"), RuntimeError);
  }
  template<std::invocable<atlasdata::ImageT&> Change>
  void rejectAtlas(std::string_view what, Change change) const {
    SCOPED_TRACE(what);
    atlasdata::AtlasT atlas;
    gmx::checkedAtlas(bytes("atlas.bin"), "atlas").UnPackTo(&atlas);
    EXPECT_NO_THROW(gmx::checkedAtlas(pack(atlas), "atlas"));
    change(*atlas.images.front());
    EXPECT_THROW(gmx::checkedAtlas(pack(atlas), "atlas"), RuntimeError);
  }
};

// The packer once read the credits as a catalog with four billion sprites, and that took all the memory of the computer.
TEST_F(DataCheckTest, FilesWithAnotherSchemaAreNoCatalogs) {
  for (const auto* file : {"credits.bin", "atlas.bin", "rooms/rmAlley.room", "text/en.text", "atlas.ktx2"}) {
    EXPECT_THROW(gmx::checkedCatalog(bytes(file), file), RuntimeError) << file;
  }
  EXPECT_THROW(gmx::checkedRoom(bytes("credits.bin"), "credits"), RuntimeError);
  EXPECT_THROW(gmx::checkedAtlas(bytes("credits.bin"), "credits"), RuntimeError);
  EXPECT_THROW(gmx::checkedCatalog({}, "empty"), RuntimeError);
}

TEST_F(DataCheckTest, SpritesHaveSensibleValues) {
  rejectCatalog("sprites.bin", "billions of frames", [](auto& catalog) { catalog.sprites.front()->frames = std::numeric_limits<u32>::max(); });
  rejectCatalog("sprites.bin", "no frames", [](auto& catalog) { catalog.sprites.front()->frames = 0; });
  rejectCatalog("sprites.bin", "too many frames together", [](auto& catalog) {
    for (auto& sprite : catalog.sprites) sprite->frames = 999;
  });
  rejectCatalog("sprites.bin", "a huge size", [](auto& catalog) { *catalog.sprites.front()->size = {1'000'000, 1}; });
  rejectCatalog("sprites.bin", "a negative mask", [](auto& catalog) { *catalog.sprites.front()->mask = {0, 0, -1, 5}; });
  rejectCatalog("sprites.bin", "a name of another directory", [](auto& catalog) { catalog.sprites.front()->name = "../secret"; });
}

TEST_F(DataCheckTest, ParentsAndFontsFormNoCircle) {
  rejectCatalog("objects.bin", "its own parent", [](auto& catalog) { catalog.objects.front()->parent = catalog.objects.front()->name; });
  rejectCatalog("objects.bin", "two parents of each other", [](auto& catalog) {
    catalog.objects[0]->parent = catalog.objects[1]->name;
    catalog.objects[1]->parent = catalog.objects[0]->name;
  });
  rejectCatalog("objects.bin", "a parent that is missing", [](auto& catalog) { catalog.objects.front()->parent = "objMissing"; });
  rejectCatalog("fonts.bin", "its own fallback", [](auto& catalog) { catalog.fonts.front()->fallback = catalog.fonts.front()->name; });
  rejectCatalog("fonts.bin", "two fallbacks of each other", [](auto& catalog) {
    catalog.fonts[0]->fallback = catalog.fonts[1]->name;
    catalog.fonts[1]->fallback = catalog.fonts[0]->name;
  });
  rejectCatalog("fonts.bin", "no letters", [](auto& catalog) { catalog.fonts.front()->glyphs.clear(); });
  rejectCatalog("sounds.bin", "a loud sound", [](auto& catalog) { catalog.sounds.front()->volume = 1'000; });
  rejectCatalog("sounds.bin", "no number", [](auto& catalog) { catalog.sounds.front()->volume = nan; });
}

TEST_F(DataCheckTest, RoomsHaveSensibleValues) {
  rejectRoom("huge bounds", [](auto& room) { *room.bounds = {0, 0, 2'000'000'000, 2'000'000'000}; });
  rejectRoom("no camera", [](auto& room) { *room.camera = {0, 0, 0, 270}; });
  rejectRoom("a place that is no number", [](auto& room) { *room.objects.front()->position = {nan, 0}; });
  rejectRoom("an endless place", [](auto& room) { *room.objects.front()->position = {0, infinity}; });
  rejectRoom("a huge scale", [](auto& room) { *room.objects.front()->scale = {1e9F, 1}; });
  rejectRoom("a frame that is no number", [](auto& room) { room.objects.front()->frame = nan; });
  rejectRoom("a way to another directory", [](auto& room) { room.objects.front()->destination = "../../secret"; });
  rejectRoom("too many tiles", [](auto& room) { room.tile_layers.front()->tiles.resize(60'000, room.tile_layers.front()->tiles.front()); });
}

TEST_F(DataCheckTest, ImagesStayInsideOfTheAtlas) {
  rejectAtlas("a negative offset", [](auto& image) { *image.offset = {-1, 0}; });
  rejectAtlas("pixels beyond the image", [](auto& image) { *image.offset = {image.size->x(), 0}; });
  rejectAtlas("an empty place", [](auto& image) { *image.place = {0, 0, 0, 0}; });
  const auto pages = readKtx(root / "atlas.ktx2");
  const glm::ivec2 page(pages.width, pages.height);
  const auto& atlas = gmx::AtlasIndex::of(root);
  EXPECT_NO_THROW(atlas.expectInside(page, pages.layers));
  EXPECT_THROW(atlas.expectInside(page, pages.layers - 1), RuntimeError);
  EXPECT_THROW(atlas.expectInside(page / 2, pages.layers), RuntimeError);
}

// One wrong byte leads to an error or to another valid value, but never to a crash.
TEST_F(DataCheckTest, DamagedBytesAreNoDanger) {
  std::mt19937 random(1);
  const auto damage = [&](std::string_view file, const auto& check) {
    const auto original = bytes(file);
    for (i32 round = 0; round < 300; ++round) {
      auto changed = original;
      changed[random() % changed.size()] = static_cast<u8>(random());
      try {
        check(changed);
      } catch (const RuntimeError&) {
      }
    }
    for (usize size = 0; size < 64; ++size) EXPECT_THROW(check(std::vector(original.begin(), original.begin() + static_cast<isize>(size))), RuntimeError);
  };
  damage("sounds.bin", [](const auto& data) { gmx::checkedCatalog(data, "sounds"); });
  damage("objects.bin", [](const auto& data) { gmx::checkedCatalog(data, "objects"); });
  damage("rooms/rmAlley.room", [](const auto& data) { gmx::checkedRoom(data, "alley"); });
}

TEST_F(DataCheckTest, OnlyFilesOfASensibleSizeAreRead) {
  EXPECT_THROW(gmx::readBinaryFile(root), RuntimeError) << "A directory";
  EXPECT_THROW(gmx::readBinaryFile(root / "missing.bin"), RuntimeError);
  const auto path = std::filesystem::path(testing::TempDir()) / "large.bin";
  gmx::writeBinaryFile(path, {});
  // The file has a hole, so it takes no space.
  std::filesystem::resize_file(path, 65 << 20);
  EXPECT_THROW(gmx::readBinaryFile(path), RuntimeError);
  std::filesystem::remove(path);
}

}
}
