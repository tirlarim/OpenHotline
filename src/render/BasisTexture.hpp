#pragma once

#include <types/types.h>

#include <span>
#include <string_view>
#include <vector>

namespace openhotline {

enum class TextureFormat { Astc4x4, Bc7, Rgba8 };

constexpr TextureFormat selectTextureFormat(bool supportsAstc, bool supportsBc) {
  if (supportsAstc) return TextureFormat::Astc4x4;
  if (supportsBc) return TextureFormat::Bc7;
  return TextureFormat::Rgba8;
}

struct TexturePixels {
  u32 width;
  u32 height;
  usize bytesPerRow;
  std::vector<u8> bytes;
};

TexturePixels transcodeUastc(std::span<const u8> encoded, TextureFormat format, std::string_view name);

}
