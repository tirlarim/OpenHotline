#pragma once
#include "atlas_generated.h"
#include "catalog_generated.h"
#include "room_generated.h"
#include <types/types.h>
#include <filesystem>
#include <span>

namespace oh::gmx {

// Read a catalog, an atlas index or a room only through these functions. They check its structure and its values, so a damaged
// or a wrong file ends with an error and not with a lack of memory, an endless loop or a read outside of the data. The result
// is a view of the bytes. The path is only for the message.
const catalogdata::Catalog& checkedCatalog(std::span<const u8> bytes, const std::filesystem::path& path);
const atlasdata::Atlas& checkedAtlas(std::span<const u8> bytes, const std::filesystem::path& path);
const roomdata::Room& checkedRoom(std::span<const u8> bytes, const std::filesystem::path& path);

}
