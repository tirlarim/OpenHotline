#pragma once
#include <types/types.h>
#include <filesystem>
#include <span>
#include <vector>

namespace oh::gmx {

// Refuses anything that is not a file or that is far too large for the game, before it takes memory for it.
std::vector<u8> readBinaryFile(const std::filesystem::path& path);
void writeBinaryFile(const std::filesystem::path& path, std::span<const u8> bytes);

}
