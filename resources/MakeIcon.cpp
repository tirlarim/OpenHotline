// Writes the icon of the app with all sizes that macOS needs, or the one picture that the iPad needs.
// The sips tool of macOS could scale the picture too, but it always smooths it, and pixel art has to stay sharp.
#include "CoreFoundationReference.hpp"
#include "PngImage.hpp"
#include "errors/RuntimeError.hpp"
#include <logger/Logger.hpp>
#include <types/types.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <array>
#include <exception>
#include <filesystem>

namespace oh {
namespace {

// The sides in points. Each one needs a picture for normal displays and one with twice the pixels for Retina displays.
constexpr std::array<i32, 5> sides{16, 32, 128, 256, 512};
constexpr std::array<i32, 2> scales{1, 2};

// The iPad takes one opaque picture and makes the other sizes itself.
constexpr i32 ipadSide = 1'024;

Reference<CGContextRef> makeCanvas(i32 side, u8* pixels = nullptr, CGImageAlphaInfo alpha = kCGImageAlphaPremultipliedLast) {
  const Reference<CGColorSpaceRef> space(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
  const auto length = static_cast<usize>(side);
  Reference<CGContextRef> canvas(CGBitmapContextCreate(pixels, length, length, 8, length * 4, space.get(), static_cast<u32>(alpha)));
  if (!canvas) throw RuntimeError("Could not create an icon of {} pixels", side);
  return canvas;
}

Reference<CGImageRef> resize(CGImageRef picture, i32 side, CGImageAlphaInfo alpha = kCGImageAlphaPremultipliedLast) {
  const auto canvas = makeCanvas(side, nullptr, alpha);
  CGContextSetInterpolationQuality(canvas.get(), kCGInterpolationNone);
  CGContextDrawImage(canvas.get(), CGRectMake(0, 0, side, side), picture);
  return Reference<CGImageRef>(CGBitmapContextCreateImage(canvas.get()));
}

void makeIcon(const std::filesystem::path& source, const std::filesystem::path& output) {
  auto png = readPng(source);
  if (png.width != png.height) throw RuntimeError("The icon is not a square: {}x{}", png.width, png.height);
  const Reference<CGImageRef> picture(CGBitmapContextCreateImage(makeCanvas(png.width, png.pixels.data()).get()));

  const auto& name = output.native();
  const Reference<CFURLRef> url(CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const u8*>(name.data()),
                                                                        static_cast<CFIndex>(name.size()), false));
  const bool ipad = output.extension() == ".png";
  const Reference<CGImageDestinationRef> icon(
      url ? CGImageDestinationCreateWithURL(url.get(), ipad ? CFSTR("public.png") : CFSTR("com.apple.icns"),
                                            ipad ? 1 : sides.size() * scales.size(), nullptr)
          : nullptr);
  if (!icon) throw RuntimeError("Could not create the icon: {}", output.string());
  if (ipad) {
    CGImageDestinationAddImage(icon.get(), resize(picture.get(), ipadSide, kCGImageAlphaNoneSkipLast).get(), nullptr);
    if (!CGImageDestinationFinalize(icon.get())) throw RuntimeError("Could not write the icon: {}", output.string());
    return;
  }
  for (const auto side : sides) {
    for (const auto scale : scales) {
      // The density tells a Retina picture from a normal one with the same number of pixels.
      const i32 density = 72 * scale;
      const Reference<CFNumberRef> number(CFNumberCreate(nullptr, kCFNumberSInt32Type, &density));
      std::array<const void*, 2> keys{kCGImagePropertyDPIWidth, kCGImagePropertyDPIHeight};
      std::array<const void*, 2> values{number.get(), number.get()};
      const Reference<CFDictionaryRef> properties(CFDictionaryCreate(nullptr, keys.data(), values.data(), keys.size(),
                                                                     &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
      CGImageDestinationAddImage(icon.get(), resize(picture.get(), side * scale).get(), properties.get());
    }
  }
  if (!CGImageDestinationFinalize(icon.get())) throw RuntimeError("Could not write the icon: {}", output.string());
}

}
}

i32 main(i32 argc, char* argv[]) try {
  if (argc != 3) throw oh::RuntimeError("Usage: make_openhotline_icon PNG ICNS|PNG");
  oh::makeIcon(argv[1], argv[2]);
  return 0;
} catch (const std::exception& error) {
  Logger::critical("{}", error.what());
  return 1;
}
