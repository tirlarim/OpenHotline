#pragma once

#include "Definitions.hpp"

#include <types/types.h>

#include <filesystem>
#include <string_view>
#include <vector>

namespace openhotline::gmx {

// The definitions of a packed game. The file needs no parsing, so a lookup reads only the fields of one resource.
class Catalog {
public:
  static constexpr std::string_view fileName = "Catalog.bin";

  // Opens the catalog once and keeps it. A GMX checkout has none. Call this from the main thread.
  static const Catalog* of(const std::filesystem::path& root);

  Object object(std::string_view name) const;
  Sprite sprite(std::string_view name) const;
  std::filesystem::path background(std::string_view name) const;
  Font font(std::string_view name) const;
  SoundFile sound(std::string_view name) const;
  // Every image of the game.
  std::vector<std::filesystem::path> textures() const;

private:
  explicit Catalog(std::filesystem::path root);

  std::filesystem::path root_;
  std::vector<u8> bytes_;
};

// Packs the definitions with paths relative to the root. The bundle has KTX2 files in place of the PNG files.
std::vector<u8> packCatalog(const Definitions& definitions, const std::filesystem::path& root);

}
