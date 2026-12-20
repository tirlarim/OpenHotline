#include "PngImage.hpp"
#include "CoreFoundationReference.hpp"
#include "errors/RuntimeError.hpp"
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>

namespace oh {

PngImage readPng(const std::filesystem::path& path) {
  const auto& name = path.native();
  const Reference<CFURLRef> url(CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const u8*>(name.data()),
                                                                        static_cast<CFIndex>(name.size()), false));
  const Reference<CGImageSourceRef> source(url ? CGImageSourceCreateWithURL(url.get(), nullptr) : nullptr);
  const Reference<CGImageRef> picture(source ? CGImageSourceCreateImageAtIndex(source.get(), 0, nullptr) : nullptr);
  if (!picture) throw RuntimeError("Could not read image: {}", path.string());

  const auto width = CGImageGetWidth(picture.get());
  const auto height = CGImageGetHeight(picture.get());
  // The atlas has no room for a larger image.
  constexpr usize sizeLimit = 4'096;
  if (width > sizeLimit || height > sizeLimit) throw RuntimeError("The image {} is too large: {}x{}", path.string(), width, height);
  PngImage image{static_cast<i32>(width), static_cast<i32>(height), std::vector<u8>(width * height * 4)};
  const Reference<CGColorSpaceRef> space(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
  const Reference<CGContextRef> context(CGBitmapContextCreate(image.pixels.data(), width, height, 8, width * 4, space.get(),
                                                              static_cast<u32>(kCGImageAlphaPremultipliedLast)));
  if (!context) throw RuntimeError("Could not decode image: {}", path.string());
  CGContextSetBlendMode(context.get(), kCGBlendModeCopy);
  CGContextDrawImage(context.get(), CGRectMake(0, 0, static_cast<f64>(width), static_cast<f64>(height)), picture.get());
  return image;
}

}
