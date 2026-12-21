// Puts the game data into the app bundle: the baked JSON files and music, the sounds, and all images in one atlas.
#include "PngImage.hpp"
#include "atlas_generated.h"
#include "catalog_generated.h"
#include "errors/RuntimeError.hpp"
#include "gmx/BinaryFile.hpp"
#include "gmx/DataChecks.hpp"
#include "gmx/MaskShape.hpp"
#include "gmx/RoomFile.hpp"
#include "render/KtxFile.hpp"
#include <logger/Logger.hpp>
#include <types/types.h>
#include <taskflow/algorithm/for_each.hpp>
#include <taskflow/taskflow.hpp>
#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace oh {
namespace {

namespace fs = std::filesystem;

constexpr i32 pageSize = 1'024;
// The pixels around an image repeat its neighbors in the PNG file, so a sample on the very edge finds the same color.
constexpr i32 border = 1;

// An image without its transparent edges.
struct Cut {
  std::string name;
  PngImage png;
  PixelRect visible;

  // Clamps to the edge like the sampler of the renderer.
  const u8* pixel(i32 x, i32 y) const {
    const auto column = std::clamp(visible.x + x, 0, png.width - 1);
    const auto row = std::clamp(visible.y + y, 0, png.height - 1);
    return &png.pixels[(static_cast<usize>(row) * static_cast<usize>(png.width) + static_cast<usize>(column)) * 4];
  }
  // The pixels with their border.
  std::vector<u8> block() const {
    std::vector<u8> pixels;
    pixels.reserve(static_cast<usize>((visible.width + 2 * border) * (visible.height + 2 * border)) * 4);
    for (i32 y = -border; y < visible.height + border; ++y) {
      for (i32 x = -border; x < visible.width + border; ++x) pixels.insert(pixels.end(), pixel(x, y), pixel(x, y) + 4);
    }
    return pixels;
  }
};

PixelRect visiblePart(const PngImage& png) {
  auto left = png.width, top = png.height, right = 0, bottom = 0;
  for (i32 y = 0; y < png.height; ++y) {
    for (i32 x = 0; x < png.width; ++x) {
      if (png.pixels[(static_cast<usize>(y) * static_cast<usize>(png.width) + static_cast<usize>(x)) * 4 + 3] == 0) continue;
      left = std::min(left, x);
      top = std::min(top, y);
      right = std::max(right, x + 1);
      bottom = std::max(bottom, y + 1);
    }
  }
  // Keep one pixel of an empty image.
  return right == 0 ? PixelRect{0, 0, 1, 1} : PixelRect{left, top, right - left, bottom - top};
}

// Places rectangles on a page from the top. It remembers how far each column is filled.
class Page {
public:
  // Returns the place whose lower edge is the highest.
  std::optional<glm::ivec2> add(i32 width, i32 height) {
    std::optional<glm::ivec2> best;
    for (usize index = 0; index < steps_.size() && steps_[index].x + width <= pageSize; ++index) {
      i32 y = 0;
      for (usize next = index; next < steps_.size() && steps_[next].x < steps_[index].x + width; ++next) y = std::max(y, steps_[next].y);
      if (y + height <= pageSize && (!best || y < best->y)) best = glm::ivec2(steps_[index].x, y);
    }
    if (best) fill(best->x, best->x + width, best->y + height);
    return best;
  }

private:
  // A step begins at x and is filled down to y. It ends where the next one begins.
  void fill(i32 left, i32 right, i32 y) {
    i32 behind = 0;
    for (const auto& step : steps_) {
      if (step.x <= right) behind = step.y;
    }
    std::erase_if(steps_, [&](auto step) { return step.x >= left && step.x <= right; });
    steps_.emplace_back(left, y);
    if (right < pageSize) steps_.emplace_back(right, behind);
    std::ranges::sort(steps_, {}, &glm::ivec2::x);
  }

  std::vector<glm::ivec2> steps_{{0, 0}};
};

std::map<std::string, PngImage> readImages(const std::map<std::string, fs::path>& files) {
  std::vector<std::pair<std::string, PngImage>> images;
  for (const auto& [name, file] : files) images.emplace_back(name, PngImage{});
  tf::Executor executor;
  tf::Taskflow tasks;
  tasks.for_each_index(usize{0}, images.size(), usize{1}, [&](usize index) { images[index].second = readPng(files.at(images[index].first)); });
  executor.run(tasks).get();
  return {std::make_move_iterator(images.begin()), std::make_move_iterator(images.end())};
}

void packAtlas(const std::map<std::string, PngImage>& images, const fs::path& game) {
  std::vector<Cut> cuts;
  for (const auto& [name, png] : images) cuts.push_back({.name = name, .png = png, .visible = visiblePart(png)});

  // Large images first, so the small ones fill the gaps.
  std::ranges::stable_sort(cuts, std::ranges::greater{}, [](const Cut& cut) { return std::pair(cut.visible.height, cut.visible.width); });
  std::vector<Page> pages;
  PixelLayers atlas{pageSize, pageSize, 0, {}};
  struct Place {
    u32 layer;
    glm::ivec2 corner;
  };
  // Many frames are the same picture in different places. They share their pixels.
  std::map<std::pair<i32, std::vector<u8>>, Place> placed;
  atlasdata::AtlasT index;
  for (const auto& cut : cuts) {
    const auto width = cut.visible.width + 2 * border;
    const auto height = cut.visible.height + 2 * border;
    auto [entry, added] = placed.try_emplace({width, cut.block()});
    auto& place = entry->second;
    if (added) {
      if (width > pageSize || height > pageSize) throw RuntimeError("{} is larger than a page of the atlas", cut.name);
      std::optional<glm::ivec2> corner;
      for (usize layer = 0; !corner; ++layer) {
        if (layer == pages.size()) {
          pages.emplace_back();
          atlas.pixels.resize(atlas.pixels.size() + static_cast<usize>(pageSize) * pageSize * 4);
        }
        corner = pages[layer].add(width, height);
        if (corner) place = {static_cast<u32>(layer), *corner};
      }
      const auto& block = entry->first.second;
      const auto rowBytes = static_cast<usize>(width) * 4;
      for (i32 y = 0; y < height; ++y) {
        const auto target = ((static_cast<usize>(place.layer) * pageSize + static_cast<usize>(place.corner.y + y)) * pageSize +
                             static_cast<usize>(place.corner.x)) * 4;
        std::copy_n(block.begin() + static_cast<isize>(static_cast<usize>(y) * rowBytes), rowBytes, atlas.pixels.begin() + static_cast<isize>(target));
      }
    }
    auto& image = *index.images.emplace_back(std::make_unique<atlasdata::ImageT>());
    image.name = cut.name;
    image.layer = place.layer;
    image.place = std::make_unique<atlasdata::Rect>(place.corner.x + border, place.corner.y + border, cut.visible.width, cut.visible.height);
    image.offset = std::make_unique<atlasdata::Pixel>(cut.visible.x, cut.visible.y);
    image.size = std::make_unique<atlasdata::Pixel>(cut.png.width, cut.png.height);
  }
  atlas.layers = static_cast<u32>(pages.size());
  writeKtx(game / "atlas.ktx2", atlas);

  std::ranges::sort(index.images, {}, [](const auto& image) -> const std::string& { return image->name; });
  flatbuffers::FlatBufferBuilder builder;
  atlasdata::FinishAtlasBuffer(builder, atlasdata::Atlas::Pack(builder, &index));
  gmx::writeBinaryFile(game / "atlas.bin", {builder.GetBufferPointer(), builder.GetSize()});
  Logger::info("Packed {} images with {} different pictures into {} pages", cuts.size(), placed.size(), pages.size());
}

// Bakes the shapes of the precise masks into the catalog of the sprites: what collides in each frame, and what all frames show.
std::vector<u8> withShapes(std::span<const u8> bytes, const fs::path& file, const std::map<std::string, PngImage>& images) {
  catalogdata::CatalogT catalog;
  gmx::checkedCatalog(bytes, file).UnPackTo(&catalog);
  usize shaped = 0;
  for (auto& sprite : catalog.sprites) {
    sprite->shapes.clear();
    sprite->steady.reset();
    if (!sprite->precise) continue;
    std::vector<const PngImage*> frames;
    for (u32 frame = 0; frame < sprite->frames; ++frame) frames.push_back(&images.at(fmt::format("{}_{}", sprite->name, frame)));
    const auto& mask = *sprite->mask;
    const PixelRect box{mask.x(), mask.y(), mask.width(), mask.height()};
    const auto opaqueIn = [](const PngImage& png, i32 x, i32 y) {
      return x >= 0 && y >= 0 && x < png.width && y < png.height &&
             png.pixels[(static_cast<usize>(y) * static_cast<usize>(png.width) + static_cast<usize>(x)) * 4 + 3] != 0;
    };
    bool anyShape = false;
    for (const auto* png : frames) {
      auto& frame = *sprite->shapes.emplace_back(std::make_unique<catalogdata::FrameShapeT>());
      for (const auto& part : gmx::maskShape(box, [&](i32 x, i32 y) { return opaqueIn(*png, x, y); })) frame.boxes.emplace_back(part.x, part.y, part.width, part.height);
      anyShape = anyShape || !frame.boxes.empty();
    }
    if (!anyShape) sprite->shapes.clear();
    const auto everywhere = [&](i32 x, i32 y) { return std::ranges::all_of(frames, [&](const PngImage* png) { return opaqueIn(*png, x, y); }); };
    if (frames.size() > 1 && gmx::steadyBox(box, everywhere)) {
      sprite->steady = std::make_unique<catalogdata::FrameShapeT>();
      for (const auto& part : gmx::maskShape(box, everywhere)) sprite->steady->boxes.emplace_back(part.x, part.y, part.width, part.height);
    }
    if (anyShape || sprite->steady) ++shaped;
  }
  flatbuffers::FlatBufferBuilder builder;
  catalogdata::FinishCatalogBuffer(builder, catalogdata::Catalog::Pack(builder, &catalog));
  Logger::info("Baked the shapes of {} precise masks", shaped);
  return {builder.GetBufferPointer(), builder.GetBufferPointer() + builder.GetSize()};
}

// Media files have the name of their resource.
struct Media {
  std::map<std::string, fs::path> images;
  // The baked catalog with the sprites.
  fs::path sprites;
  std::vector<fs::path> sounds;
  // Baked already, because AAC takes longer to encode than all the rest together.
  std::vector<fs::path> music;
};

// The track among the baked files.
fs::path bakedMusic(std::string_view name, const std::vector<fs::path>& baked) {
  const auto track = std::ranges::find_if(baked, [&](const fs::path& file) { return file.extension() == ".m4a" && file.stem() == name; });
  if (track == baked.end()) throw RuntimeError("resources/music/{}.ogg is missing. Run scripts/import_gmx.py.", name);
  return *track;
}

Media findMedia(const fs::path& resources, const std::vector<fs::path>& baked) {
  Media media;
  std::set<std::string> tilesets;
  for (const auto& file : baked) {
    if (file.extension() == ".room") {
      const gmx::RoomFile room(file);
      for (const auto* layer : *room.data().tile_layers()) tilesets.insert(layer->tileset()->str());
      for (const auto* background : *room.data().backgrounds()) tilesets.insert(background->tileset()->str());
      continue;
    }
    if (file.extension() == ".text" || file.extension() == ".m4a") continue;
    const auto bytes = gmx::readBinaryFile(file);
    // Files with another schema are no catalogs. Read as one, they can seem to have billions of sprites.
    if (bytes.size() >= 2 * sizeof(flatbuffers::uoffset_t) && !catalogdata::CatalogBufferHasIdentifier(bytes.data())) continue;
    const auto& catalog = gmx::checkedCatalog(bytes, file);
    if (catalog.sprites()) {
      media.sprites = file;
      for (const auto* sprite : *catalog.sprites()) {
        for (u32 frame = 0; frame < sprite->frames(); ++frame) {
          const auto name = fmt::format("{}_{}", sprite->name()->string_view(), frame);
          media.images.emplace(name, resources / "sprites" / (name + ".png"));
        }
      }
    }
    if (catalog.fonts()) {
      for (const auto* font : *catalog.fonts()) media.images.emplace(font->name()->str(), resources / "fonts" / (font->name()->str() + ".png"));
    }
    if (catalog.sounds()) {
      for (const auto* sound : *catalog.sounds()) media.sounds.push_back(fs::path("sounds") / (sound->name()->str() + ".wav"));
    }
    if (catalog.music()) {
      for (const auto* track : *catalog.music()) media.music.push_back(bakedMusic(track->string_view(), baked));
    }
  }
  for (const auto& name : tilesets) media.images.emplace(name, resources / "tilesets" / (name + ".png"));
  return media;
}

std::string depfilePath(const fs::path& path) {
  std::string escaped;
  for (const auto character : path.native()) {
    if (character == ' ' || character == '#') escaped += '\\';
    if (character == '$') escaped += '$';
    escaped += character;
  }
  return escaped;
}

void packGame(const fs::path& resources, const fs::path& game, const fs::path& stamp, const std::vector<fs::path>& baked) {
  const auto media = findMedia(resources, baked);
  std::string inputs;
  const auto require = [&](const fs::path& file) {
    if (!fs::is_regular_file(file)) throw RuntimeError("{} is missing. Run scripts/import_gmx.py.", file.string());
    inputs += " " + depfilePath(file);
  };
  for (const auto& [name, file] : media.images) require(file);
  for (const auto& file : media.sounds) require(resources / file);

  // Keep the current bundle intact until everything is ready.
  const auto pending = stamp.parent_path() / "PendingGame";
  fs::remove_all(pending);
  fs::create_directories(pending / "rooms");
  fs::create_directories(pending / "text");
  fs::create_directories(pending / "sounds");
  fs::create_directories(pending / "music");
  const auto images = readImages(media.images);
  packAtlas(images, pending);
  for (const auto& file : baked) {
    if (file.extension() == ".m4a") continue;
    const auto* const directory = file.extension() == ".room" ? "rooms" : file.extension() == ".text" ? "text" : "";
    if (file == media.sprites) {
      gmx::writeBinaryFile(pending / file.filename(), withShapes(gmx::readBinaryFile(file), file, images));
    } else {
      fs::copy_file(file, pending / directory / file.filename());
    }
  }
  for (const auto& file : media.sounds) fs::copy_file(resources / file, pending / file);
  for (const auto& file : media.music) fs::copy_file(file, pending / "music" / file.filename());
  fs::create_directories(game.parent_path());
  fs::remove_all(game);
  fs::rename(pending, game);

  const auto dependencies = depfilePath(stamp) + ":" + inputs + "\n";
  auto depfile = stamp;
  gmx::writeBinaryFile(depfile.replace_extension(".d"), std::span(reinterpret_cast<const u8*>(dependencies.data()), dependencies.size()));
  gmx::writeBinaryFile(stamp, {});
}

}
}

i32 main(i32 argc, char* argv[]) try {
  if (argc < 5) throw oh::RuntimeError("Usage: pack_openhotline_game RESOURCES GAME STAMP BAKED_FILE...");
  oh::packGame(argv[1], argv[2], argv[3], {argv + 4, argv + argc});
  return 0;
} catch (const std::exception& error) {
  Logger::critical("Could not pack the game: {}", error.what());
  return 1;
}
