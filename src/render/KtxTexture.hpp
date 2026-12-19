#pragma once

#include <filesystem>

#import <Metal/Metal.h>

namespace openhotline {

id<MTLTexture> readKtxTexture(id<MTLDevice> device, const std::filesystem::path& path);

}
