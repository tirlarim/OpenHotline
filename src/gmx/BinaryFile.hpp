#pragma once

#include <types/types.h>

#include <filesystem>
#include <span>
#include <vector>

namespace openhotline::gmx {

std::vector<u8> readBinaryFile(const std::filesystem::path& path);
void writeBinaryFile(const std::filesystem::path& path, std::span<const u8> bytes);

}
