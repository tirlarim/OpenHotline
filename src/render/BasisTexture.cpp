#include "BasisTexture.hpp"

#include "errors/RuntimeError.hpp"

#include <basisu_transcoder.h>

#include <limits>
#include <mutex>
#include <string_view>

namespace openhotline {
namespace {

constexpr u32 blockWidth = 4;
constexpr u32 blockBytes = 16;
constexpr u32 premultipliedAlpha = 1;

basist::transcoder_texture_format basisFormat(TextureFormat format) {
  switch (format) {
    case TextureFormat::Astc4x4: return basist::transcoder_texture_format::cTFASTC_LDR_4x4_RGBA;
    case TextureFormat::Bc7: return basist::transcoder_texture_format::cTFBC7_RGBA;
    case TextureFormat::Rgba8: return basist::transcoder_texture_format::cTFRGBA32;
  }
  throw RuntimeError("Invalid texture format");
}

}

TexturePixels transcodeUastc(std::span<const u8> encoded, TextureFormat format, std::string_view name) {
  static std::once_flag initialized;
  std::call_once(initialized, basist::basisu_transcoder_init);

  basist::ktx2_transcoder transcoder;
  if (encoded.empty() || encoded.size() > std::numeric_limits<u32>::max() ||
      !transcoder.init(encoded.data(), static_cast<u32>(encoded.size()))) {
    throw RuntimeError("Invalid KTX2 texture: {}", name);
  }
  const auto width = transcoder.get_width();
  const auto height = transcoder.get_height();
  if (!transcoder.is_uastc() || transcoder.get_faces() != 1 || transcoder.get_layers() != 0 ||
      transcoder.get_levels() != 1 || width == 0 || height == 0 ||
      width % blockWidth != 0 || height % blockWidth != 0 ||
      transcoder.get_dfd_transfer_func() != basist::KTX2_KHR_DF_TRANSFER_LINEAR ||
      (transcoder.get_dfd_flags() & premultipliedAlpha) == 0) {
    throw RuntimeError("Expected a single-level premultiplied UASTC LDR texture: {}", name);
  }
  if (const auto* orientation = transcoder.find_key("KTXorientation")) {
    if (orientation->size() != 3 || (*orientation)[0] != 'r' || (*orientation)[1] != 'd' || (*orientation)[2] != 0) {
      throw RuntimeError("Unexpected KTX2 texture orientation: {}", name);
    }
  }

  const auto blocks = static_cast<usize>(width / blockWidth) * (height / blockWidth);
  if (transcoder.get_level_index()[0].m_uncompressed_byte_length.get_uint64() != blocks * blockBytes ||
      !transcoder.start_transcoding()) {
    throw RuntimeError("Could not prepare UASTC texture: {}", name);
  }

  // Basis counts pixels for RGBA8 and 4×4 blocks for both compressed targets.
  const auto pixels = format == TextureFormat::Rgba8;
  const auto units = pixels ? static_cast<usize>(width) * height : blocks;
  const auto unitBytes = pixels ? 4U : blockBytes;
  if (units > std::numeric_limits<u32>::max()) throw RuntimeError("Texture is too large: {}", name);
  const auto rowUnits = pixels ? width : width / blockWidth;
  TexturePixels result{width, height, static_cast<usize>(rowUnits) * unitBytes, std::vector<u8>(units * unitBytes)};
  if (!transcoder.transcode_image_level(0, 0, 0, result.bytes.data(), static_cast<u32>(units), basisFormat(format))) {
    throw RuntimeError("Could not transcode UASTC texture: {}", name);
  }
  return result;
}

}
