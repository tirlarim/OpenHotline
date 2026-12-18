#include "StaticRenderer.hpp"

#import <ImageIO/ImageIO.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <simd/simd.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace openhotline {
namespace {

struct Vertex {
  simd_float2 position;
  simd_float2 uv;
  simd_float4 tint;
};
static_assert(sizeof(Vertex) == 32);

constexpr auto imageLayout = kCGBitmapByteOrder32Little | static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst);

float unit(std::uint32_t value, unsigned shift) {
  return static_cast<float>((value >> shift) & 255U) / 255.0F;
}

simd_float4 rgba(std::uint32_t packed) {
  return {unit(packed, 0), unit(packed, 8), unit(packed, 16), unit(packed, 24)};
}

MTL4LibraryFunctionDescriptor* function(id<MTLLibrary> library, NSString* name) {
  auto* descriptor = [MTL4LibraryFunctionDescriptor new];
  descriptor.library = library;
  descriptor.name = name;
  return descriptor;
}

id<MTLTexture> readTexture(id<MTLDevice> device, const std::filesystem::path& path) {
  auto* url = [NSURL fileURLWithPath:@(path.c_str())];
  CGImageSourceRef source = CGImageSourceCreateWithURL((__bridge CFURLRef)url, nullptr);
  if (!source) throw std::runtime_error("Could not open GMX texture: " + path.string());
  CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, nullptr);
  CFRelease(source);
  if (!image) throw std::runtime_error("Could not decode GMX texture: " + path.string());

  const auto width = CGImageGetWidth(image);
  const auto height = CGImageGetHeight(image);
  const auto stride = width * 4;
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat
      width:width height:height mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) {
    CGImageRelease(image);
    throw std::runtime_error("Could not allocate GMX texture: " + path.string());
  }

  std::vector<std::uint8_t> pixels(stride * height);
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGContextRef context = CGBitmapContextCreate(pixels.data(), width, height, 8, stride, space, imageLayout);
  CGColorSpaceRelease(space);
  if (!context) {
    CGImageRelease(image);
    throw std::runtime_error("Could not prepare GMX texture pixels: " + path.string());
  }
  CGContextSetBlendMode(context, kCGBlendModeCopy);
  CGContextDrawImage(context, CGRectMake(0, 0, static_cast<double>(width), static_cast<double>(height)), image);
  CGContextRelease(context);
  CGImageRelease(image);
  [texture replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0
               withBytes:pixels.data() bytesPerRow:stride];
  texture.label = @(path.filename().c_str());
  return texture;
}

void appendQuad(std::vector<Vertex>& vertices, const SpriteDraw& draw, PixelRect camera, id<MTLTexture> texture) {
  const auto tw = texture ? static_cast<int>(texture.width) : draw.source.width;
  const auto th = texture ? static_cast<int>(texture.height) : draw.source.height;
  auto source = draw.source;
  if (!source.width && !source.height) source = {0, 0, tw, th};
  if (source.width <= 0 || source.height <= 0 || source.x < 0 || source.y < 0 ||
      source.x > tw - source.width || source.y > th - source.height) {
    throw std::runtime_error("GMX source rectangle exceeds its texture: " + draw.texture.string());
  }

  const auto width = static_cast<float>(source.width);
  const auto height = static_cast<float>(source.height);
  const auto radians = draw.rotation * std::numbers::pi_v<float> / 180;
  const auto cosine = std::cos(radians);
  const auto sine = std::sin(radians);
  const auto tint = rgba(draw.color);
  constexpr std::array corners{Point{0, 0}, Point{1, 0}, Point{0, 1}, Point{0, 1}, Point{1, 0}, Point{1, 1}};
  for (const auto [u, v] : corners) {
    const float x = (u * width - draw.origin.x) * draw.scale.x;
    const float y = (v * height - draw.origin.y) * draw.scale.y;
    const float viewX = draw.position.x + x * cosine + y * sine - static_cast<float>(camera.x);
    const float viewY = draw.position.y - x * sine + y * cosine - static_cast<float>(camera.y);
    const bool end = draw.shadow && (draw.shadow->horizontal ? u : v) == 1;
    vertices.push_back({
        {viewX * 2 / static_cast<float>(camera.width) - 1, 1 - viewY * 2 / static_cast<float>(camera.height)},
        {(static_cast<float>(source.x) + u * width) / static_cast<float>(tw),
         (static_cast<float>(source.y) + v * height) / static_cast<float>(th)},
        end ? rgba(draw.shadow->endColor) : tint
    });
  }
}

struct TextureBinding {
  id<MTLTexture> texture;
  id<MTL4ArgumentTable> arguments;
};

}

id<MTLRenderPipelineState> makePipeline(id<MTL4Compiler> compiler, id<MTLLibrary> library,
                                        NSString* vertex, NSString* fragment, BlendMode blend) {
  auto* descriptor = [MTL4RenderPipelineDescriptor new];
  descriptor.vertexFunctionDescriptor = function(library, vertex);
  descriptor.fragmentFunctionDescriptor = function(library, fragment);
  auto* color = descriptor.colorAttachments[0];
  color.pixelFormat = scenePixelFormat;
  if (blend == BlendMode::PremultipliedAlpha) {
    color.blendingState = MTL4BlendStateEnabled;
    color.sourceRGBBlendFactor = MTLBlendFactorOne;
    color.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
    color.sourceAlphaBlendFactor = MTLBlendFactorOne;
    color.destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
  } else if (blend == BlendMode::Subtract) {
    color.blendingState = MTL4BlendStateEnabled;
    color.rgbBlendOperation = MTLBlendOperationReverseSubtract;
    color.sourceRGBBlendFactor = MTLBlendFactorOne;
    color.destinationRGBBlendFactor = MTLBlendFactorOne;
    color.sourceAlphaBlendFactor = MTLBlendFactorZero;
    color.destinationAlphaBlendFactor = MTLBlendFactorOne;
  }

  NSError* error = nil;
  id<MTLRenderPipelineState> state = [compiler newRenderPipelineStateWithDescriptor:descriptor
      compilerTaskOptions:nil error:&error];
  if (!state) throw std::runtime_error(std::string("Could not create the Metal 4 pipeline: ") +
                                       error.localizedDescription.UTF8String);
  return state;
}

id<MTLTexture> renderStaticScene(const GmxScene& scene, id<MTLDevice> device,
                                  id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> spritePipeline,
                                  id<MTLRenderPipelineState> shadowPipeline) {
  const auto width = static_cast<NSUInteger>(scene.camera.width);
  const auto height = static_cast<NSUInteger>(scene.camera.height);
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat
      width:width height:height mipmapped:NO];
  descriptor.storageMode = MTLStorageModeShared;
  descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
  id<MTLTexture> target = [device newTextureWithDescriptor:descriptor];
  if (!target) throw std::runtime_error("Could not allocate the GMX frame texture");
  target.label = @"GMX logical frame";

  std::map<std::filesystem::path, TextureBinding> textures;
  std::vector<Vertex> vertices;
  vertices.reserve(scene.draws.size() * 6);
  for (const auto& draw : scene.draws) {
    auto [entry, added] = textures.try_emplace(draw.texture);
    if (added && !draw.shadow) entry->second.texture = readTexture(device, draw.texture);
    appendQuad(vertices, draw, scene.camera, entry->second.texture);
  }

  NSError* error = nil;
  id<MTLResidencySet> resources = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&error];
  if (!resources) throw std::runtime_error("Could not create the GMX frame residency set");
  [resources addAllocation:target];

  id<MTLBuffer> buffer = nil;
  if (!vertices.empty()) {
    buffer = [device newBufferWithBytes:vertices.data() length:vertices.size() * sizeof(Vertex)
                               options:MTLResourceStorageModeShared];
    if (!buffer) throw std::runtime_error("Could not allocate the GMX vertex buffer");
    [resources addAllocation:buffer];

    auto* bindings = [MTL4ArgumentTableDescriptor new];
    bindings.maxBufferBindCount = 1;
    bindings.maxTextureBindCount = 1;
    for (auto& [path, entry] : textures) {
      entry.arguments = [device newArgumentTableWithDescriptor:bindings error:&error];
      if (!entry.arguments) throw std::runtime_error("Could not bind GMX texture: " + path.string());
      [entry.arguments setAddress:buffer.gpuAddress atIndex:0];
      if (entry.texture) {
        [entry.arguments setTexture:entry.texture.gpuResourceID atIndex:0];
        [resources addAllocation:entry.texture];
      }
    }
  }
  [resources commit];

  id<MTL4CommandAllocator> allocator = [device newCommandAllocator];
  id<MTL4CommandBuffer> commands = [device newCommandBuffer];
  id<MTLSharedEvent> finished = [device newSharedEvent];
  if (!allocator || !commands || !finished) throw std::runtime_error("Could not create the GMX render submission");

  [commands beginCommandBufferWithAllocator:allocator];
  [commands useResidencySet:resources];
  auto* pass = [MTL4RenderPassDescriptor new];
  auto* attachment = pass.colorAttachments[0];
  attachment.texture = target;
  attachment.loadAction = MTLLoadActionClear;
  attachment.storeAction = MTLStoreActionStore;
  const auto clear = rgba(scene.clearColor);
  attachment.clearColor = MTLClearColorMake(clear.x, clear.y, clear.z, clear.w);
  id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
  if (!encoder) throw std::runtime_error("Could not begin the GMX static render pass");

  for (std::size_t index = 0; index < scene.draws.size();) {
    const auto& draw = scene.draws[index];
    auto end = index + 1;
    while (end < scene.draws.size() && scene.draws[end].texture == draw.texture) ++end;
    const auto& binding = textures.at(draw.texture);
    [encoder setRenderPipelineState:draw.shadow ? shadowPipeline : spritePipeline];
    [encoder setArgumentTable:binding.arguments atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:(end - index) * 6];
    index = end;
  }
  [encoder endEncoding];
  [commands endCommandBuffer];
  id<MTL4CommandBuffer> list[] = {commands};
  [queue commit:list count:1];
  [queue signalEvent:finished value:1];
  if (![finished waitUntilSignaledValue:1 timeoutMS:3000]) throw std::runtime_error("GMX frame rendering timed out");
  return target;
}

void writeScenePNG(id<MTLTexture> texture, const std::filesystem::path& output) {
  const auto width = texture.width;
  const auto height = texture.height;
  const auto stride = width * 4;
  std::vector<std::uint8_t> pixels(stride * height);
  [texture getBytes:pixels.data() bytesPerRow:stride fromRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0];

  auto* url = [NSURL fileURLWithPath:@(output.c_str())];
  CGImageDestinationRef destination = CGImageDestinationCreateWithURL((__bridge CFURLRef)url, CFSTR("public.png"), 1, nullptr);
  if (!destination) throw std::runtime_error("Could not open the PNG output: " + output.string());
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGDataProviderRef provider = CGDataProviderCreateWithData(nullptr, pixels.data(), pixels.size(), nullptr);
  CGImageRef image = CGImageCreate(width, height, 8, 32, stride, space, imageLayout, provider,
                                    nullptr, false, kCGRenderingIntentDefault);
  bool saved = false;
  if (image) {
    CGImageDestinationAddImage(destination, image, nullptr);
    saved = CGImageDestinationFinalize(destination);
    CGImageRelease(image);
  }
  CFRelease(destination);
  CGDataProviderRelease(provider);
  CGColorSpaceRelease(space);
  if (!saved) throw std::runtime_error("Could not save the GMX frame: " + output.string());
}

}
