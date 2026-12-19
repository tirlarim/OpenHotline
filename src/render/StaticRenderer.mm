#include "StaticRenderer.hpp"

#include "ShaderTypes.h"
#include "errors/RuntimeError.hpp"
#include "scene/PauseMenu.hpp"
#include "scene/ScreenFade.hpp"
#include "scene/WalkSession.hpp"

#import <ImageIO/ImageIO.h>

#include <absl/container/flat_hash_map.h>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/trigonometric.hpp>

#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <optional>
#include <random>
#include <simd/simd.h>
#include <string>
#include <vector>

namespace openhotline {
namespace {

constexpr auto imageLayout = kCGBitmapByteOrder32Little | static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst);

f32 unit(u32 value, u32 shift) {
  return static_cast<f32>((value >> shift) & 255U) / 255.0F;
}

simd_float4 rgba(u32 packed) {
  return {unit(packed, 0), unit(packed, 8), unit(packed, 16), unit(packed, 24)};
}

MTL4LibraryFunctionDescriptor* function(id<MTLLibrary> library, NSString* name) {
  auto* descriptor = [MTL4LibraryFunctionDescriptor new];
  descriptor.library = library;
  descriptor.name = name;
  return descriptor;
}

id<MTLTexture> generateTexture(id<MTLDevice> device, NSUInteger size, const std::vector<u32>& pixels) {
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat width:size height:size mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) throw RuntimeError("Could not allocate a generated texture");
  [texture replaceRegion:MTLRegionMake2D(0, 0, size, size) mipmapLevel:0 withBytes:pixels.data() bytesPerRow:size * 4];
  return texture;
}

// With premultiplied blending, a pixel with color but no alpha adds to the picture.
std::vector<u32> lightPixels() {
  constexpr auto size = lightTextureSize;
  std::vector<u32> pixels;
  pixels.reserve(static_cast<usize>(size * size));
  for (i32 y = 0; y < size; ++y) {
    for (i32 x = 0; x < size; ++x) {
      const auto offset = glm::vec2(x, y) + 0.5F - static_cast<f32>(size) * 0.5F;
      const auto level = std::max(0.0F, 1 - glm::length(offset) * 2 / static_cast<f32>(size));
      pixels.push_back(static_cast<u32>(std::lround(level * 255)) * 0x010101U);
    }
  }
  return pixels;
}

id<MTLTexture> readTexture(id<MTLDevice> device, const std::filesystem::path& path) {
  if (path == solidTexture) return generateTexture(device, 1, {0xffffffff});
  if (path == additiveTexture) return generateTexture(device, 1, {0x00ffffff});
  if (path == lightTexture) return generateTexture(device, lightTextureSize, lightPixels());
  auto* url = [NSURL fileURLWithPath:@(path.c_str())];
  CGImageSourceRef source = CGImageSourceCreateWithURL((__bridge CFURLRef)url, nullptr);
  if (!source) throw RuntimeError("Could not open GMX texture: {}", path.string());
  CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, nullptr);
  CFRelease(source);
  if (!image) throw RuntimeError("Could not decode GMX texture: {}", path.string());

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
    throw RuntimeError("Could not allocate GMX texture: {}", path.string());
  }

  std::vector<u8> pixels(stride * height);
  CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGContextRef context = CGBitmapContextCreate(pixels.data(), width, height, 8, stride, space, imageLayout);
  CGColorSpaceRelease(space);
  if (!context) {
    CGImageRelease(image);
    throw RuntimeError("Could not prepare GMX texture pixels: {}", path.string());
  }
  CGContextSetBlendMode(context, kCGBlendModeCopy);
  CGContextDrawImage(context, CGRectMake(0, 0, static_cast<f64>(width), static_cast<f64>(height)), image);
  CGContextRelease(context);
  CGImageRelease(image);
  [texture replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0
               withBytes:pixels.data() bytesPerRow:stride];
  texture.label = @(path.filename().c_str());
  return texture;
}

glm::vec2 origin(PixelRect rectangle) { return {rectangle.x, rectangle.y}; }
glm::vec2 size(PixelRect rectangle) { return {rectangle.width, rectangle.height}; }

void appendQuad(std::vector<SpriteVertex>& vertices, const SpriteDraw& draw, glm::vec2 viewOrigin, glm::vec2 viewSize,
                id<MTLTexture> texture, const FollowCamera* follow = nullptr) {
  const auto tw = texture ? static_cast<i32>(texture.width) : draw.source.width;
  const auto th = texture ? static_cast<i32>(texture.height) : draw.source.height;
  auto source = draw.source;
  if (!source.width && !source.height) source = {0, 0, tw, th};
  if (source.width <= 0 || source.height <= 0 || source.x < 0 || source.y < 0 ||
      source.x > tw - source.width || source.y > th - source.height) {
    throw RuntimeError("GMX source rectangle exceeds its texture: {}", draw.texture.string());
  }

  const auto width = static_cast<f32>(source.width);
  const auto height = static_cast<f32>(source.height);
  const auto radians = glm::radians(draw.rotation);
  const auto cosine = std::cos(radians);
  const auto sine = std::sin(radians);
  const glm::mat2 rotation(cosine, -sine, sine, cosine);
  const auto viewAngle = follow ? glm::radians(follow->angle) : 0;
  const auto viewCosine = std::cos(viewAngle);
  const auto viewSine = std::sin(viewAngle);
  const glm::mat2 viewRotation(viewCosine, viewSine, -viewSine, viewCosine);
  const glm::vec2 sourceSize(width, height);
  const auto tint = rgba(draw.color);
  constexpr std::array corners{glm::vec2{0, 0}, glm::vec2{1, 0}, glm::vec2{0, 1},
                               glm::vec2{0, 1}, glm::vec2{1, 0}, glm::vec2{1, 1}};
  for (const auto uv : corners) {
    const glm::vec2 lean{uv.x == 0 ? uv.y * draw.slant : 0, 0};
    const auto world = draw.position + rotation * ((uv * sourceSize - draw.origin) * draw.scale + lean);
    const auto view = follow ? viewRotation * (world - follow->center) + viewSize * 0.5F
                             : world - viewOrigin;
    const bool end = draw.gradient && (draw.gradient->horizontal ? uv.x : uv.y) == 1;
    vertices.push_back({
        {view.x * 2 / viewSize.x - 1, 1 - view.y * 2 / viewSize.y},
        {(static_cast<f32>(source.x) + uv.x * width) / static_cast<f32>(tw),
         (static_cast<f32>(source.y) + uv.y * height) / static_cast<f32>(th)},
        draw.corners ? rgba((*draw.corners)[static_cast<usize>(uv.y) * 2 + static_cast<usize>(uv.x)]) :
        end ? rgba(draw.gradient->endColor) : tint,
        draw.additive ? 0.0F : 1.0F,
        draw.white ? 1.0F : 0.0F
    });
  }
}

struct TextureBinding {
  id<MTLTexture> texture;
  id<MTL4ArgumentTable> arguments;
};

// The dark blue edge of the picture. GMX subtracts a circle with a new random radius and tint in every step.
class VignetteFlicker {
public:
  static constexpr usize segments = 48;
  static constexpr usize vertexCount = segments * 3;

  void append(std::vector<SpriteVertex>& vertices, const SceneVignette& vignette, u64 step) {
    if (step_ != step) {
      std::uniform_real_distribution<f32> amount(0, 1);
      radius_ = amount(random_);
      tint_ = amount(random_);
      step_ = step;
    }
    const auto radius = (vignette.radius + radius_ * vignette.radiusVariation) * 2.0F / vignette.view;
    const auto start = rgba(vignette.edgeColor);
    const auto color = start + (rgba(vignette.maxEdgeColor) - start) * tint_;
    const auto edge = [&](usize segment) {
      const auto angle = glm::radians(360.0F * static_cast<f32>(segment) / static_cast<f32>(segments));
      return SpriteVertex{{std::cos(angle) * radius.x, std::sin(angle) * radius.y}, {}, color, 1};
    };
    for (usize segment = 0; segment < segments; ++segment) {
      vertices.push_back({{}, {}, {0, 0, 0, 1}, 1});
      vertices.push_back(edge(segment));
      vertices.push_back(edge(segment + 1));
    }
  }

private:
  f32 radius_ = 0;
  f32 tint_ = 0;
  std::optional<u64> step_;
  std::mt19937 random_{std::random_device{}()};
};

// One vertex buffer per frame slot, so a frame never overwrites vertices that the GPU still reads.
class FrameVertices {
public:
  FrameVertices() = default;
  FrameVertices(id<MTLDevice> device, id<MTLResidencySet> residency) : device_(device), residency_(residency) {}

  // Copies the vertices into the buffer of a finished slot and returns their address.
  // A larger frame replaces only that buffer. The other slots can still be in flight.
  MTLGPUAddress upload(const std::vector<SpriteVertex>& vertices, usize slot) {
    auto& buffer = buffers_.at(slot);
    const auto bytes = vertices.size() * sizeof(SpriteVertex);
    if (bytes > buffer.length) {
      id<MTLBuffer> larger = [device_ newBufferWithLength:std::max(bytes, buffer.length * 2)
                                                  options:MTLResourceStorageModeShared];
      if (!larger) throw RuntimeError("Could not allocate {} bytes of frame vertices", bytes);
      if (buffer) [residency_ removeAllocation:buffer];
      [residency_ addAllocation:larger];
      [residency_ commit];
      buffer = larger;
    }
    std::memcpy(buffer.contents, vertices.data(), bytes);
    return buffer.gpuAddress;
  }

private:
  id<MTLDevice> device_;
  id<MTLResidencySet> residency_;
  std::array<id<MTLBuffer>, maxFramesInFlight> buffers_;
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
    color.sourceRGBBlendFactor = MTLBlendFactorZero;
    color.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceColor;
    color.sourceAlphaBlendFactor = MTLBlendFactorZero;
    color.destinationAlphaBlendFactor = MTLBlendFactorOne;
  }

  NSError* error = nil;
  id<MTLRenderPipelineState> state = [compiler newRenderPipelineStateWithDescriptor:descriptor
      compilerTaskOptions:nil error:&error];
  if (!state) throw RuntimeError("Could not create the Metal 4 pipeline: {}", error.localizedDescription.UTF8String);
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
  if (!target) throw RuntimeError("Could not allocate the GMX frame texture");
  target.label = @"GMX logical frame";

  std::map<std::filesystem::path, TextureBinding> textures;
  std::vector<SpriteVertex> vertices;
  vertices.reserve(scene.draws.size() * 6);
  for (const auto& draw : scene.draws) {
    auto [entry, added] = textures.try_emplace(draw.texture);
    if (added && !draw.texture.empty()) entry->second.texture = readTexture(device, draw.texture);
    appendQuad(vertices, draw, origin(scene.camera), size(scene.camera), entry->second.texture);
  }

  NSError* error = nil;
  id<MTLResidencySet> resources = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&error];
  if (!resources) throw RuntimeError("Could not create the GMX frame residency set");
  [resources addAllocation:target];

  id<MTLBuffer> buffer = nil;
  if (!vertices.empty()) {
    buffer = [device newBufferWithBytes:vertices.data() length:vertices.size() * sizeof(SpriteVertex)
                               options:MTLResourceStorageModeShared];
    if (!buffer) throw RuntimeError("Could not allocate the GMX vertex buffer");
    [resources addAllocation:buffer];

    auto* bindings = [MTL4ArgumentTableDescriptor new];
    bindings.maxBufferBindCount = 1;
    bindings.maxTextureBindCount = 1;
    for (auto& [path, entry] : textures) {
      entry.arguments = [device newArgumentTableWithDescriptor:bindings error:&error];
      if (!entry.arguments) throw RuntimeError("Could not bind GMX texture: {}", path.string());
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
  if (!allocator || !commands || !finished) throw RuntimeError("Could not create the GMX render submission");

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
  if (!encoder) throw RuntimeError("Could not begin the GMX static render pass");

  for (usize index = 0; index < scene.draws.size();) {
    const auto& draw = scene.draws[index];
    auto end = index + 1;
    while (end < scene.draws.size() && scene.draws[end].texture == draw.texture) ++end;
    const auto& binding = textures.at(draw.texture);
    [encoder setRenderPipelineState:draw.subtract ? shadowPipeline : spritePipeline];
    [encoder setArgumentTable:binding.arguments atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:(end - index) * 6];
    index = end;
  }
  [encoder endEncoding];
  [commands endCommandBuffer];
  id<MTL4CommandBuffer> list[] = {commands};
  [queue commit:list count:1];
  [queue signalEvent:finished value:1];
  if (![finished waitUntilSignaledValue:1 timeoutMS:3000]) throw RuntimeError("GMX frame rendering timed out");
  return target;
}

void writeScenePNG(id<MTLTexture> texture, const std::filesystem::path& output) {
  const auto width = texture.width;
  const auto height = texture.height;
  const auto stride = width * 4;
  std::vector<u8> pixels(stride * height);
  [texture getBytes:pixels.data() bytesPerRow:stride fromRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0];

  auto* url = [NSURL fileURLWithPath:@(output.c_str())];
  CGImageDestinationRef destination = CGImageDestinationCreateWithURL((__bridge CFURLRef)url, CFSTR("public.png"), 1, nullptr);
  if (!destination) throw RuntimeError("Could not open the PNG output: {}", output.string());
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
  if (!saved) throw RuntimeError("Could not save the GMX frame: {}", output.string());
}

struct ScanlineRenderer::Resources {
  // Metal 4 reads constants through addresses, which need this alignment at most.
  static constexpr usize stride = 256;
  static_assert(sizeof(ScanlineUniforms) <= stride);

  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  id<MTLTexture> tile;
  id<MTL4ArgumentTable> arguments;
  simd_float2 guiSize;
  simd_float2 offset{};
  std::optional<u64> step;
  std::mt19937 random{std::random_device{}()};
};

ScanlineRenderer::ScanlineRenderer(const ScanlineArt& art, id<MTLDevice> device, id<MTL4CommandQueue> queue,
                                   id<MTLRenderPipelineState> pipeline)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  state.queue = queue;
  state.pipeline = pipeline;
  state.tile = readTexture(device, art.tile.texture);
  state.guiSize = {static_cast<f32>(art.gui.width), static_cast<f32>(art.gui.height)};
  state.uniforms = [device newBufferWithLength:maxFramesInFlight * Resources::stride options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxTextureBindCount = 1;
  descriptor.maxBufferBindCount = 1;
  state.arguments = [device newArgumentTableWithDescriptor:descriptor error:nil];
  if (!state.uniforms || !state.residency || !state.arguments) {
    throw RuntimeError("Could not bind the GMX scanline overlay");
  }
  [state.arguments setTexture:state.tile.gpuResourceID atIndex:0];
  [state.residency addAllocation:state.tile];
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [state.queue addResidencySet:state.residency];
}

ScanlineRenderer::~ScanlineRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void ScanlineRenderer::encode(id<MTL4RenderCommandEncoder> encoder, glm::vec2 viewScale, FrameTime time) {
  auto& state = *resources_;
  const auto offset = time.slot * Resources::stride;
  // objScanlines samples random(32) independently on each axis in every Draw GUI event.
  // GMX draws once per step.
  if (state.step != time.step) {
    std::uniform_real_distribution<f32> phase(0, 32);
    state.offset = {phase(state.random), phase(state.random)};
    state.step = time.step;
  }
  const ScanlineUniforms uniforms{state.guiSize * simd_float2{viewScale.x, viewScale.y}, state.offset};
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

struct DarknessRenderer::Resources {
  struct Speck {
    glm::vec2 position;
    f32 direction;
    f32 turn;
    f32 size;
  };

  // Constants must start at a multiple of 256 bytes.
  static constexpr usize stride = (sizeof(DarknessUniforms) + 255) / 256 * 256;

  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  id<MTL4ArgumentTable> arguments;
  std::array<Speck, darknessSpecks> specks;
  // The flicker of one step.
  f32 base = 1;
  std::array<f32, darknessLights> flicker{};
  std::array<f32, darknessSpecks> twinkle{};
  std::optional<u64> step;
  std::mt19937 random{std::random_device{}()};
};

DarknessRenderer::DarknessRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  state.queue = queue;
  state.pipeline = pipeline;
  state.uniforms = [device newBufferWithLength:maxFramesInFlight * Resources::stride options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxBufferBindCount = 1;
  state.arguments = [device newArgumentTableWithDescriptor:descriptor error:nil];
  if (!state.uniforms || !state.residency || !state.arguments) throw RuntimeError("Could not bind the lights of a dark room");
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [queue addResidencySet:state.residency];
  std::uniform_real_distribution<f32> amount(0, 1);
  for (auto& speck : state.specks) {
    speck = {{amount(state.random) * 480, amount(state.random) * 270}, amount(state.random) * 360, amount(state.random) * 8 - 4,
             1 + amount(state.random) * 3};
  }
}

DarknessRenderer::~DarknessRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void DarknessRenderer::encode(id<MTL4RenderCommandEncoder> encoder, std::span<const ViewLight> lights, glm::vec2 view, FrameTime time) {
  auto& state = *resources_;
  if (state.step != time.step) {
    std::uniform_real_distribution<f32> amount(0, 1);
    state.base = amount(state.random);
    for (auto& value : state.flicker) value = amount(state.random);
    for (auto& value : state.twinkle) value = amount(state.random);
    for (auto& speck : state.specks) {
      const auto radians = glm::radians(speck.direction);
      // The dust drifts in the view and comes back on the other side.
      const auto area = view + 32.0F;
      speck.position = glm::mod(speck.position + speck.size * glm::vec2(std::cos(radians), -std::sin(radians)) + area, area);
      speck.direction += speck.turn;
      if (amount(state.random) * 30 < 1) speck.turn = amount(state.random) * 8 - 4;
    }
    state.step = time.step;
  }
  DarknessUniforms uniforms{};
  // make_color_hsv(155, 5-random(5), 250+random(5))
  const auto level = (250 + 5 * state.base) / 255;
  const auto saturation = (5 - 5 * state.base) / 255;
  uniforms.base = {level * (1 - saturation), level * (1 - saturation * 0.65F), level, 1};
  uniforms.view = {view.x, view.y};
  uniforms.lightCount = static_cast<u32>(std::min<usize>(lights.size(), darknessLights));
  for (usize index = 0; index < uniforms.lightCount; ++index) {
    const auto& light = lights[index];
    const auto flicker = state.flicker[index];
    const auto color = light.person ? light.color : light.color * (0.9F + 0.1F * flicker);
    uniforms.lights[index] = {{color.r, color.g, color.b, 1}, {light.position.x, light.position.y},
                              light.person ? light.radius + 4 * flicker : light.radius * (1 + 0.1F * flicker)};
  }
  for (usize index = 0; index < state.specks.size(); ++index) {
    const auto& speck = state.specks[index];
    uniforms.specks[index] = {{1, 1, 1, 1}, {speck.position.x - 16, speck.position.y - 16}, speck.size + 0.5F * state.twinkle[index]};
  }
  const auto offset = time.slot * Resources::stride;
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

struct PauseRenderer::Resources {
  // Metal 4 reads constants through addresses, which need this alignment at most.
  static constexpr usize stride = 256;
  static_assert(sizeof(PauseUniforms) <= stride);

  id<MTLDevice> device;
  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  id<MTLTexture> picture;
  id<MTL4ArgumentTable> arguments;
};

PauseRenderer::PauseRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  state.device = device;
  state.queue = queue;
  state.pipeline = pipeline;
  state.uniforms = [device newBufferWithLength:maxFramesInFlight * Resources::stride options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxTextureBindCount = 1;
  descriptor.maxBufferBindCount = 1;
  state.arguments = [device newArgumentTableWithDescriptor:descriptor error:nil];
  if (!state.uniforms || !state.residency || !state.arguments) throw RuntimeError("Could not bind the pause picture");
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [queue addResidencySet:state.residency];
}

PauseRenderer::~PauseRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

bool PauseRenderer::holds(glm::uvec2 size) const {
  const auto picture = resources_->picture;
  return picture && picture.width == size.x && picture.height == size.y;
}

id<MTLTexture> PauseRenderer::createPicture(glm::uvec2 size) {
  auto& state = *resources_;
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat
      width:size.x height:size.y mipmapped:NO];
  descriptor.storageMode = MTLStorageModePrivate;
  descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
  id<MTLTexture> picture = [state.device newTextureWithDescriptor:descriptor];
  if (!picture) throw RuntimeError("Could not allocate the pause picture");
  picture.label = @"Paused game";
  if (state.picture) [state.residency removeAllocation:state.picture];
  [state.residency addAllocation:picture];
  [state.residency commit];
  [state.arguments setTexture:picture.gpuResourceID atIndex:0];
  state.picture = picture;
  return picture;
}

void PauseRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const PausePicture& look, glm::vec2 pixelSize, usize slot) {
  auto& state = *resources_;
  const auto offset = slot * Resources::stride;
  const auto shift = look.offset * pixelSize;
  const PauseUniforms uniforms{{look.tint.r, look.tint.g, look.tint.b, 1}, {shift.x, shift.y}, {look.firstAlpha, look.secondAlpha}};
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  // The picture can come from an earlier pass of the same submission. Metal 4 does not track that.
  [encoder barrierAfterQueueStages:MTLStageFragment beforeStages:MTLStageFragment visibilityOptions:MTL4VisibilityOptionDevice];
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

struct SceneRenderer::Resources {
  id<MTLDevice> device;
  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> sprites;
  id<MTLRenderPipelineState> shadows;
  id<MTLResidencySet> residency;
  FrameVertices vertices;
  id<MTLTexture> white;
  std::map<std::filesystem::path, TextureBinding> textures;
  std::vector<SpriteVertex> frame;
  VignetteFlicker vignette;
};

SceneRenderer::SceneRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> sprites,
                                 id<MTLRenderPipelineState> shadows)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  state.device = device;
  state.queue = queue;
  state.sprites = sprites;
  state.shadows = shadows;
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat width:1 height:1 mipmapped:NO];
  descriptor.storageMode = MTLStorageModeShared;
  descriptor.usage = MTLTextureUsageShaderRead;
  state.white = [device newTextureWithDescriptor:descriptor];
  if (!state.residency || !state.white) throw RuntimeError("Could not allocate the scene renderer resources");
  constexpr u32 white = 0xffffffff;
  state.vertices = FrameVertices(device, state.residency);
  [state.white replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:&white bytesPerRow:4];
  [queue addResidencySet:state.residency];
}

SceneRenderer::~SceneRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void SceneRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const GmxScene& scene, FrameTime time) {
  auto& state = *resources_;
  const auto spriteVertices = (scene.draws.size() + 1) * 6;
  const auto vignetteVertices = scene.vignette ? VignetteFlicker::vertexCount : 0;
  bool newTextures = false;
  state.frame.clear();
  state.frame.reserve(spriteVertices + vignetteVertices);
  const auto add = [&](const SpriteDraw& draw) {
    auto [iterator, inserted] = state.textures.try_emplace(draw.texture);
    auto& binding = iterator->second;
    if (inserted) {
      binding.texture = draw.texture.empty() ? state.white : readTexture(state.device, draw.texture);
      auto* descriptor = [MTL4ArgumentTableDescriptor new];
      descriptor.maxBufferBindCount = 1;
      descriptor.maxTextureBindCount = 1;
      binding.arguments = [state.device newArgumentTableWithDescriptor:descriptor error:nil];
      if (!binding.arguments) throw RuntimeError("Could not bind a scene texture");
      [binding.arguments setTexture:binding.texture.gpuResourceID atIndex:0];
      [state.residency addAllocation:binding.texture];
      newTextures = true;
    }
    appendQuad(state.frame, draw, origin(scene.camera), size(scene.camera), draw.texture.empty() ? nil : binding.texture);
  };
  const SpriteDraw backdrop{{}, {0, 0, 1, 1}, {}, {},
                            {static_cast<f32>(scene.camera.width), static_cast<f32>(scene.camera.height)},
                            0, scene.clearColor};
  add(backdrop);
  for (const auto& draw : scene.draws) add(draw);
  if (scene.vignette) state.vignette.append(state.frame, *scene.vignette, time.step);
  if (newTextures) [state.residency commit];
  const auto address = state.vertices.upload(state.frame, time.slot);

  // Metal copies an argument table at each draw, so frames in flight can share the table of a texture.
  const auto bind = [&](const SpriteDraw& draw) {
    const auto& binding = state.textures.at(draw.texture);
    [binding.arguments setAddress:address atIndex:0];
    [encoder setArgumentTable:binding.arguments atStages:MTLRenderStageVertex | MTLRenderStageFragment];
  };
  const auto encode = [&](const SpriteDraw& draw, usize index, usize count) {
    [encoder setRenderPipelineState:draw.subtract ? state.shadows : state.sprites];
    bind(draw);
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:count * 6];
  };
  encode(backdrop, 0, 1);
  for (usize index = 0; index < scene.draws.size();) {
    const auto& draw = scene.draws[index];
    auto end = index + 1;
    while (end < scene.draws.size() && scene.draws[end].texture == draw.texture &&
           scene.draws[end].subtract == draw.subtract) ++end;
    encode(draw, index + 1, end - index);
    index = end;
  }
  if (scene.vignette) {
    [encoder setRenderPipelineState:state.shadows];
    bind(backdrop);
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:spriteVertices vertexCount:vignetteVertices];
  }
}

struct WalkRenderer::Resources {
  struct Quad {
    SpriteDraw draw;
    TextureBinding binding;
  };

  struct Layer {
    Quad scenery;
    std::vector<usize> doors;
    i32 depth = 0;
  };

  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLRenderPipelineState> subtract;
  VignetteFlicker vignette;
  FrameVertices vertices;
  id<MTLResidencySet> residency;
  std::vector<Layer> layers;
  std::vector<Quad> doors;
  // Keyed by the path string. Comparing path objects splits them into components and is too slow per sprite.
  absl::flat_hash_map<std::string, Quad> actorTextures;
  std::vector<SpriteDraw> actorDraws;
  std::vector<SpriteVertex> frame;
  struct Binding {
    id<MTL4ArgumentTable> table;
    bool subtract = false;
    bool operator==(const Binding&) const = default;
  };
  std::vector<Binding> bindings;
  std::unique_ptr<DarknessRenderer> darkness;
};

WalkRenderer::WalkRenderer(const WalkRoom& room, id<MTLDevice> device, id<MTL4CommandQueue> queue,
                           id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows, id<MTLRenderPipelineState> darkness)
    : resources_(std::make_unique<Resources>()) {
  auto& resources = *resources_;
  if (!room.lights.empty()) resources.darkness = std::make_unique<DarknessRenderer>(device, queue, darkness);
  resources.pipeline = sprites;
  resources.subtract = shadows;
  std::map<i32, Resources::Layer, std::greater<>> layers;
  layers.try_emplace(room.body.front().depth);
  for (usize index = 0; index < room.doors.size(); ++index) {
    const auto& door = room.doors[index];
    if (door.visible) layers[door.draw.depth].doors.push_back(index);
  }
  for (const auto& art : room.enemyAssets.actors) {
    if (!art.frames.empty()) layers.try_emplace(art.frames.front().depth);
  }
  layers.try_emplace(room.enemyAssets.weapons.front().depth);
  for (const auto& decoration : room.decorations) layers.try_emplace(decoration.frames.front().depth);
  for (const auto& frames : room.effectArt) {
    if (!frames.empty()) layers.try_emplace(frames.front().depth);
  }
  if (room.token) layers.try_emplace(room.token->frames.front().depth);
  layers.try_emplace(1); // objWeapon after objWeaponThrow settles.
  for (const auto& frames : room.deathFrames) {
    if (!frames.empty()) layers.try_emplace(frames.front().depth);
  }
  for (const auto& frames : room.executions) {
    if (!frames.empty()) layers.try_emplace(frames.front().depth);
  }
  layers.try_emplace(room.bullet.front().depth);
  layers.try_emplace(room.shieldArt.walk.front().depth);
  if (room.shop) layers.try_emplace(room.shop->clerk.front().depth);
  if (room.home) {
    layers.try_emplace(room.home->machineOff.depth);
    if (!room.home->openBox.empty()) layers.try_emplace(room.home->box.depth);
    if (room.home->form) layers.try_emplace(room.home->form->depth);
  }
  if (room.speaker) layers.try_emplace(room.speaker->frames.front().depth);
  if (room.aquarium) {
    for (const auto* frames : {&room.aquarium->intact, &room.aquarium->broken, &room.aquarium->water}) layers.try_emplace(frames->front().depth);
  }
  if (!room.glass.empty()) layers.try_emplace(room.glass.front().intact.depth);
  if (room.stairs) layers.try_emplace(room.stairs->arrow.depth);
  if (room.car) {
    layers.try_emplace(room.car->bottom.depth);
    layers.try_emplace(room.car->frames.front().depth);
  }
  if (room.train) {
    layers.try_emplace(room.train->draw.depth);
    layers.try_emplace(room.train->frames.front().depth);
  }
  if (room.briefcaseArt) layers.try_emplace(room.briefcaseArt->item.depth);
  if (room.dumpster) {
    layers.try_emplace(room.dumpster->frames.front().depth);
    layers.try_emplace(room.dumpster->vomitFrames.front().depth);
    layers.try_emplace(room.enemyAssets.hoboBash.front().depth);
  }
  layers.try_emplace(room.bagExecution.front().depth);
  // Reserve space for the starting actors, their shadows and weapons.
  const auto subwayCapacity = room.train ? 1 + 7 * room.train->doors.size() : 0;
  const auto carCapacity = room.car ? 2u : 0u;
  const auto alleyCapacity = room.dumpster ? 10u : 0u;
  const auto actorCapacity = 6 * room.enemies.size() + 13 + subwayCapacity + carCapacity + alleyCapacity;
  const auto quadCapacity = layers.size() + 1 + 2 * room.doors.size() + actorCapacity;
  const auto vertexCapacity = 6 * quadCapacity;
  resources.frame.reserve(vertexCapacity);
  resources.bindings.reserve(quadCapacity);
  resources.actorDraws.reserve(actorCapacity);
  NSError* error = nil;
  resources.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&error];
  if (!resources.residency) throw RuntimeError("Could not allocate the walk render pass");
  resources.vertices = FrameVertices(device, resources.residency);

  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxBufferBindCount = 1;
  descriptor.maxTextureBindCount = 1;
  const auto bind = [&](const SpriteDraw& draw, id<MTLTexture> texture) -> Resources::Quad {
    id<MTL4ArgumentTable> arguments = [device newArgumentTableWithDescriptor:descriptor error:&error];
    if (!arguments) throw RuntimeError("Could not bind a walk texture");
    [arguments setTexture:texture.gpuResourceID atIndex:0];
    [resources.residency addAllocation:texture];
    return {draw, {texture, arguments}};
  };

  // Cache the static scenery between dynamic depth layers.
  auto draw = room.scenery.draws.begin();
  // The gradient shows through the gaps between the tiles.
  auto clearColor = room.gradient ? 0U : room.scenery.clearColor;
  for (auto& [depth, layer] : layers) {
    GmxScene scenery{room.scenery.camera, clearColor, {}};
    while (draw != room.scenery.draws.end() && draw->depth >= depth) {
      scenery.draws.push_back(*draw++);
    }
    layer.scenery = bind({}, renderStaticScene(scenery, device, queue, sprites, shadows));
    layer.depth = depth;
    resources.layers.push_back(std::move(layer));
    clearColor = 0;
  }
  GmxScene foreground{room.scenery.camera, 0, {draw, room.scenery.draws.end()}};
  Resources::Layer lastLayer;
  lastLayer.depth = std::numeric_limits<i32>::min();
  lastLayer.scenery = bind({}, renderStaticScene(foreground, device, queue, sprites, shadows));
  resources.layers.push_back(std::move(lastLayer));

  resources.doors.resize(room.doors.size());
  std::map<std::filesystem::path, id<MTLTexture>> doorTextures;
  for (usize index = 0; index < room.doors.size(); ++index) {
    const auto& door = room.doors[index];
    if (!door.visible) continue;
    auto [texture, added] = doorTextures.try_emplace(door.draw.texture);
    if (added) texture->second = readTexture(device, door.draw.texture);
    resources.doors[index] = bind(door.draw, texture->second);
  }
  const auto bindActor = [&](const SpriteDraw& frame) {
    auto [texture, added] = resources.actorTextures.try_emplace(frame.texture.native());
    if (added) texture->second = bind(frame, readTexture(device, frame.texture));
  };
  for (const auto& generated : {solidTexture, additiveTexture, lightTexture}) bindActor({.texture = generated});
  for (const auto& decoration : room.decorations) {
    for (const auto& frame : decoration.frames) bindActor(frame);
  }
  for (const auto& frames : room.effectArt) {
    for (const auto& frame : frames) bindActor(frame);
  }
  const auto& hud = room.hudArt;
  for (const auto* font : {&hud.points, &hud.banner, &hud.score, &hud.scoreRising, &hud.title}) bindActor({.texture = font->texture});
  for (const auto& frame : hud.cursor) bindActor(frame);
  for (const auto& frame : hud.actions) bindActor(frame);
  for (const auto* font : {&hud.menu, &hud.description}) bindActor({.texture = font->texture});
  for (const auto& frame : hud.masks) bindActor(frame);
  bindActor(hud.phoneLine);
  for (const auto& frames : hud.faces) {
    for (const auto& frame : frames) bindActor(frame);
  }
  if (room.shop) {
    for (const auto& frame : room.shop->clerk) bindActor(frame);
    bindActor(room.shop->gift);
    bindActor(room.shop->arrow);
  }
  if (room.home) {
    const auto& home = *room.home;
    for (const auto* frames : {&home.machine, &home.openBox, &home.arrow, &home.call}) {
      for (const auto& frame : *frames) bindActor(frame);
    }
    bindActor(home.machineOff);
    if (!home.openBox.empty()) bindActor(home.box);
    if (home.form) bindActor(*home.form);
  }
  if (room.speaker) {
    for (const auto& frame : room.speaker->frames) bindActor(frame);
    bindActor(room.speaker->arrow);
  }
  for (const auto& frame : room.maskSlip) bindActor(frame);
  for (const auto& frames : room.maskSlipCovers) {
    for (const auto& frame : frames) bindActor(frame);
  }
  if (room.token) {
    for (const auto& frame : room.token->frames) bindActor(frame);
  }
  for (const auto& frame : room.bullet) bindActor(frame);
  if (room.aquarium) {
    for (const auto* frames : {&room.aquarium->intact, &room.aquarium->broken, &room.aquarium->water}) {
      for (const auto& frame : *frames) bindActor(frame);
    }
  }
  for (const auto& panel : room.glass) {
    bindActor(panel.intact);
    bindActor(panel.broken);
  }
  if (room.stairs) {
    bindActor(room.stairs->arrow);
    for (const auto& frame : room.stairs->usedArrow) bindActor(frame);
  }
  if (room.car) {
    bindActor(room.car->bottom);
    for (const auto& frame : room.car->frames) bindActor(frame);
  }
  if (room.train) {
    bindActor(room.train->draw);
    for (const auto& frame : room.train->frames) bindActor(frame);
  }
  if (room.briefcaseArt) {
    bindActor(room.briefcaseArt->item);
    bindActor(room.briefcaseArt->arrow);
  }
  if (room.dumpster) {
    bindActor(room.dumpster->arrow);
    for (const auto& frame : room.dumpster->frames) bindActor(frame);
    for (const auto& frame : room.dumpster->depositFrames) bindActor(frame);
    for (const auto& frame : room.dumpster->vomitFrames) bindActor(frame);
    for (const auto& frame : room.enemyAssets.hoboLegs) bindActor(frame);
    for (const auto& frame : room.enemyAssets.hoboBash) bindActor(frame);
  }
  for (const auto& frame : room.bagWalk) bindActor(frame);
  for (const auto& frame : room.bagAttack) bindActor(frame);
  for (const auto& frame : room.bagExecution) bindActor(frame);
  for (const auto& frame : room.body) bindActor(frame);
  for (const auto& frame : room.legs) bindActor(frame);
  for (const auto& mask : room.masks) bindActor(mask);
  for (const auto& frames : room.armedWalks) for (const auto& frame : frames) bindActor(frame);
  for (const auto& frames : room.attacks) for (const auto& frame : frames) bindActor(frame);
  for (const auto* frames : {&room.secondBarrel, &room.throat, &room.snap}) {
    for (const auto& frame : *frames) bindActor(frame);
  }
  for (const auto* frames : {&room.shieldArt.walk, &room.shieldArt.firstShot, &room.shieldArt.secondShot, &room.shieldArt.snap}) {
    for (const auto& frame : *frames) bindActor(frame);
  }
  for (const auto& frames : room.executions) for (const auto& frame : frames) bindActor(frame);
  for (const auto& art : room.enemyAssets.actors) {
    for (const auto& frame : art.frames) bindActor(frame);
  }
  for (const auto& frame : room.enemyAssets.legs) bindActor(frame);
  for (const auto& frame : room.enemyAssets.weapons) bindActor(frame);
  for (const auto& frames : room.deathFrames) {
    for (const auto& frame : frames) bindActor(frame);
  }
  [resources.residency commit];
  [queue addResidencySet:resources.residency];
  resources.queue = queue;
}

WalkRenderer::~WalkRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void WalkRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const WalkSession& player, bool leaving, glm::vec2 viewSize,
                          std::optional<glm::vec2> cursor, f32 fade, FrameTime time) {
  auto& resources = *resources_;
  const auto& camera = player.camera();
  resources.frame.clear();
  resources.bindings.clear();
  resources.actorDraws.clear();
  const auto append = [&](const Resources::Quad& quad, const SpriteDraw& pose) {
    appendQuad(resources.frame, pose, {}, viewSize, quad.binding.texture, &camera);
    resources.bindings.push_back({quad.binding.arguments});
  };
  player.appendBackgroundDraws(resources.actorDraws, viewSize);
  for (const auto& draw : resources.actorDraws) append(resources.actorTextures.at(draw.texture.native()), draw);
  resources.actorDraws.clear();
  player.appendRoomDraws(resources.actorDraws, leaving);
  player.appendEnemyDraws(resources.actorDraws);
  player.appendPlayerDraws(resources.actorDraws);
  std::ranges::stable_sort(resources.actorDraws, std::ranges::greater{}, &SpriteDraw::depth);
  auto actor = resources.actorDraws.begin();
  for (const auto& layer : resources.layers) {
    append(layer.scenery, layer.scenery.draw);
    for (const auto index : layer.doors) {
      const auto& door = resources.doors[index];
      auto pose = door.draw;
      pose.rotation = player.doors()[index].angle;
      auto shadow = pose;
      shadow.position += glm::vec2(2, 3);
      shadow.color = 0x80000000;
      append(door, shadow);
      append(door, pose);
    }
    while (actor != resources.actorDraws.end() && actor->depth == layer.depth) {
      append(resources.actorTextures.at(actor->texture.native()), *actor);
      ++actor;
    }
  }
  if (actor != resources.actorDraws.end()) throw RuntimeError("A sprite depth is missing from the walk render layers");
  // Weapons can accumulate in a persistent room as the player carries them between floors, so the frame can grow.
  // Points and the interface stay bright in a dark room.
  const auto roomQuads = resources.bindings.size();
  resources.actorDraws.clear();
  player.appendPopupDraws(resources.actorDraws);
  for (const auto& draw : resources.actorDraws) append(resources.actorTextures.at(draw.texture.native()), draw);
  resources.actorDraws.clear();
  player.appendHudDraws(resources.actorDraws, viewSize, cursor);
  for (const auto& draw : resources.actorDraws) {
    const auto& binding = resources.actorTextures.at(draw.texture.native()).binding;
    appendQuad(resources.frame, draw, {}, viewSize, binding.texture);
    resources.bindings.push_back({binding.arguments, draw.subtract});
  }
  const auto& solid = resources.actorTextures.at(solidTexture.native()).binding;
  if (fade != 0) {
    appendQuad(resources.frame, screenFade(fade, viewSize), {}, viewSize, nil);
    resources.bindings.push_back({solid.arguments, true});
  }
  resources.actorDraws.clear();
  player.appendDateDraws(resources.actorDraws, viewSize);
  for (const auto& draw : resources.actorDraws) {
    const auto& binding = resources.actorTextures.at(draw.texture.native()).binding;
    appendQuad(resources.frame, draw, {}, viewSize, binding.texture);
    resources.bindings.push_back({binding.arguments});
  }
  const auto spriteVertices = resources.frame.size();
  // objEffector draws this circle last. It stretches with the window, like the edges it darkens.
  resources.vignette.append(resources.frame, viewVignette, time.step);
  const auto address = resources.vertices.upload(resources.frame, time.slot);

  const auto encodeQuads = [&](usize first, usize last) {
    for (usize index = first; index < last;) {
      const auto [table, subtract] = resources.bindings[index];
      auto end = index + 1;
      while (end < last && resources.bindings[end] == resources.bindings[index]) ++end;
      [encoder setRenderPipelineState:subtract ? resources.subtract : resources.pipeline];
      // Metal copies the table at each draw, so frames in flight can share it.
      [table setAddress:address atIndex:0];
      [encoder setArgumentTable:table atStages:MTLRenderStageVertex | MTLRenderStageFragment];
      [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:(end - index) * 6];
      index = end;
    }
  };
  encodeQuads(0, roomQuads);
  if (resources.darkness) resources.darkness->encode(encoder, player.viewLights(viewSize), viewSize, time);
  encodeQuads(roomQuads, resources.bindings.size());
  [encoder setRenderPipelineState:resources.subtract];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:spriteVertices vertexCount:resources.frame.size() - spriteVertices];
}

}
