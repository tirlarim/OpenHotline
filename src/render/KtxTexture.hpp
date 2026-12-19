#pragma once

#include <filesystem>

#import <Metal/Metal.h>

namespace openhotline {

id<MTLTexture> readAstcTexture(id<MTLDevice> device, const std::filesystem::path& path);

}
