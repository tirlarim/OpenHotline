#include "StaticRenderer.hpp"
#include "scene/WalkSession.hpp"

#import <ImageIO/ImageIO.h>

#include <glm/mat2x2.hpp>
#include <glm/trigonometric.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <random>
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

void appendQuad(std::vector<Vertex>& vertices, const SpriteDraw& draw, PixelRect camera, id<MTLTexture> texture,
                const FollowCamera* follow = nullptr) {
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
  const auto radians = glm::radians(draw.rotation);
  const auto cosine = std::cos(radians);
  const auto sine = std::sin(radians);
  const glm::mat2 rotation(cosine, -sine, sine, cosine);
  const auto viewAngle = follow ? glm::radians(follow->angle) : 0;
  const auto viewCosine = std::cos(viewAngle);
  const auto viewSine = std::sin(viewAngle);
  const glm::mat2 viewRotation(viewCosine, viewSine, -viewSine, viewCosine);
  const glm::vec2 viewSize(camera.width, camera.height);
  const glm::vec2 sourceSize(width, height);
  const auto tint = rgba(draw.color);
  constexpr std::array corners{glm::vec2{0, 0}, glm::vec2{1, 0}, glm::vec2{0, 1},
                               glm::vec2{0, 1}, glm::vec2{1, 0}, glm::vec2{1, 1}};
  for (const auto uv : corners) {
    const auto world = draw.position + rotation * ((uv * sourceSize - draw.origin) * draw.scale);
    const auto view = follow ? viewRotation * (world - follow->center) + viewSize * 0.5F
                             : world - glm::vec2(camera.x, camera.y);
    const bool end = draw.shadow && (draw.shadow->horizontal ? uv.x : uv.y) == 1;
    vertices.push_back({
        {view.x * 2 / viewSize.x - 1, 1 - view.y * 2 / viewSize.y},
        {(static_cast<float>(source.x) + uv.x * width) / static_cast<float>(tw),
         (static_cast<float>(source.y) + uv.y * height) / static_cast<float>(th)},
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
  } else if (blend == BlendMode::Subtract || blend == BlendMode::SubtractAfterFade) {
    color.blendingState = MTL4BlendStateEnabled;
    color.rgbBlendOperation = MTLBlendOperationReverseSubtract;
    color.sourceRGBBlendFactor = MTLBlendFactorOne;
    color.destinationRGBBlendFactor = blend == BlendMode::SubtractAfterFade ?
        MTLBlendFactorBlendColor : MTLBlendFactorOne;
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

struct ScanlineRenderer::Resources {
  struct Uniforms {
    simd_float2 guiSize;
    simd_float2 offset;
  };

  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  id<MTLTexture> tile;
  id<MTL4ArgumentTable> arguments;
  std::mt19937 random{std::random_device{}()};
};

ScanlineRenderer::ScanlineRenderer(const ScanlineArt& art, id<MTLDevice> device, id<MTL4CommandQueue> queue,
                                   id<MTLRenderPipelineState> pipeline)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  state.queue = queue;
  state.pipeline = pipeline;
  state.tile = readTexture(device, art.tile.texture);
  const Resources::Uniforms initial{{static_cast<float>(art.gui.width), static_cast<float>(art.gui.height)}, {}};
  state.uniforms = [device newBufferWithBytes:&initial length:sizeof(initial) options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxTextureBindCount = 1;
  descriptor.maxBufferBindCount = 1;
  state.arguments = [device newArgumentTableWithDescriptor:descriptor error:nil];
  if (!state.uniforms || !state.residency || !state.arguments) {
    throw std::runtime_error("Could not bind the GMX scanline overlay");
  }
  [state.arguments setTexture:state.tile.gpuResourceID atIndex:0];
  [state.arguments setAddress:state.uniforms.gpuAddress atIndex:0];
  [state.residency addAllocation:state.tile];
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [state.queue addResidencySet:state.residency];
}

ScanlineRenderer::~ScanlineRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void ScanlineRenderer::encode(id<MTL4RenderCommandEncoder> encoder, float fade) {
  auto& state = *resources_;
  auto* uniforms = static_cast<Resources::Uniforms*>(state.uniforms.contents);
  // objScanlines samples random(32) independently on each axis in every Draw GUI event.
  std::uniform_real_distribution<float> phase(0, 32);
  uniforms->offset = {phase(state.random), phase(state.random)};
  const float light = 1 - std::clamp(fade, 0.0F, 1.0F);
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setBlendColorRed:light green:light blue:light alpha:1];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

struct ResultsRenderer::Resources {
  id<MTLDevice> device;
  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> sprites;
  id<MTLRenderPipelineState> shadows;
  id<MTLResidencySet> residency;
  id<MTLBuffer> vertices;
  id<MTLTexture> white;
  std::map<std::filesystem::path, TextureBinding> textures;
  std::vector<Vertex> frame;
  std::mt19937 random{std::random_device{}()};
};

ResultsRenderer::ResultsRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> sprites,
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
  if (!state.residency || !state.white) throw std::runtime_error("Could not allocate the results screen resources");
  constexpr std::uint32_t white = 0xffffffff;
  [state.white replaceRegion:MTLRegionMake2D(0, 0, 1, 1) mipmapLevel:0 withBytes:&white bytesPerRow:4];
  [queue addResidencySet:state.residency];
}

ResultsRenderer::~ResultsRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void ResultsRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const GmxScene& scene) {
  auto& state = *resources_;
  constexpr std::size_t vignetteSegments = 48;
  const auto spriteVertices = (scene.draws.size() + 1) * 6;
  const auto vignetteVertices = scene.vignette ? vignetteSegments * 3 : 0;
  const auto bytes = (spriteVertices + vignetteVertices) * sizeof(Vertex);
  bool newResources = false;
  if (bytes > state.vertices.length) {
    auto buffer = [state.device newBufferWithLength:std::max(bytes, state.vertices.length * 2)
                                                options:MTLResourceStorageModeShared];
    if (!buffer) throw std::runtime_error("Could not allocate the results screen vertices");
    if (state.vertices) [state.residency removeAllocation:state.vertices];
    state.vertices = buffer;
    [state.residency addAllocation:buffer];
    for (const auto& [path, binding] : state.textures) [binding.arguments setAddress:buffer.gpuAddress atIndex:0];
    newResources = true;
  }
  state.frame.clear();
  const auto add = [&](const SpriteDraw& draw) {
    auto [iterator, inserted] = state.textures.try_emplace(draw.texture);
    auto& binding = iterator->second;
    if (inserted) {
      binding.texture = draw.texture.empty() ? state.white : readTexture(state.device, draw.texture);
      auto* descriptor = [MTL4ArgumentTableDescriptor new];
      descriptor.maxBufferBindCount = 1;
      descriptor.maxTextureBindCount = 1;
      binding.arguments = [state.device newArgumentTableWithDescriptor:descriptor error:nil];
      if (!binding.arguments) throw std::runtime_error("Could not bind a results texture");
      [binding.arguments setAddress:state.vertices.gpuAddress atIndex:0];
      [binding.arguments setTexture:binding.texture.gpuResourceID atIndex:0];
      [state.residency addAllocation:binding.texture];
      newResources = true;
    }
    appendQuad(state.frame, draw, scene.camera, draw.shadow ? nil : binding.texture);
  };
  const SpriteDraw backdrop{{}, {0, 0, 1, 1}, {}, {},
                            {static_cast<float>(scene.camera.width), static_cast<float>(scene.camera.height)},
                            0, scene.clearColor};
  add(backdrop);
  for (const auto& draw : scene.draws) add(draw);
  if (scene.vignette) {
    std::uniform_real_distribution<float> amount(0, 1);
    const auto radius = scene.vignette->radius + amount(state.random) * scene.vignette->radiusVariation;
    const auto edgeStart = rgba(scene.vignette->edgeColor);
    const auto edgeColor = edgeStart + (rgba(scene.vignette->maxEdgeColor) - edgeStart) * amount(state.random);
    const auto edge = [&](std::size_t segment) {
      const auto angle = glm::radians(360.0F * static_cast<float>(segment) / static_cast<float>(vignetteSegments));
      return Vertex{{std::cos(angle) * radius * 2 / static_cast<float>(scene.camera.width),
                     std::sin(angle) * radius * 2 / static_cast<float>(scene.camera.height)}, {}, edgeColor};
    };
    for (std::size_t segment = 0; segment < vignetteSegments; ++segment) {
      state.frame.push_back({{}, {}, {0, 0, 0, 1}});
      state.frame.push_back(edge(segment));
      state.frame.push_back(edge(segment + 1));
    }
  }
  if (newResources) [state.residency commit];
  std::memcpy(state.vertices.contents, state.frame.data(), bytes);

  const auto encode = [&](const SpriteDraw& draw, std::size_t index, std::size_t count) {
    [encoder setRenderPipelineState:draw.shadow ? state.shadows : state.sprites];
    [encoder setArgumentTable:state.textures.at(draw.texture).arguments
                      atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:count * 6];
  };
  encode(backdrop, 0, 1);
  for (std::size_t index = 0; index < scene.draws.size();) {
    const auto& draw = scene.draws[index];
    auto end = index + 1;
    while (end < scene.draws.size() && scene.draws[end].texture == draw.texture &&
           scene.draws[end].shadow.has_value() == draw.shadow.has_value()) ++end;
    encode(draw, index + 1, end - index);
    index = end;
  }
  if (scene.vignette) {
    [encoder setRenderPipelineState:state.shadows];
    [encoder setArgumentTable:state.textures.at(backdrop.texture).arguments
                      atStages:MTLRenderStageVertex | MTLRenderStageFragment];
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
    std::vector<std::size_t> doors;
    int depth = 0;
  };

  id<MTLDevice> device;
  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLBuffer> vertices;
  id<MTLResidencySet> residency;
  PixelRect view;
  std::vector<Layer> layers;
  std::vector<Quad> doors;
  std::map<std::filesystem::path, Quad> actorTextures;
  std::vector<SpriteDraw> actorDraws;
  std::vector<Vertex> frame;
  std::vector<id<MTL4ArgumentTable>> bindings;
};

WalkRenderer::WalkRenderer(const WalkRoom& room, id<MTLDevice> device, id<MTL4CommandQueue> queue,
                           id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows)
    : resources_(std::make_unique<Resources>()) {
  auto& resources = *resources_;
  resources.device = device;
  resources.view = room.view;
  resources.pipeline = sprites;
  std::map<int, Resources::Layer, std::greater<>> layers;
  layers.try_emplace(room.body.front().depth);
  for (std::size_t index = 0; index < room.doors.size(); ++index) {
    const auto& door = room.doors[index];
    if (door.visible) layers[door.draw.depth].doors.push_back(index);
  }
  for (const auto& art : room.enemyAssets.actors) {
    if (!art.frames.empty()) layers.try_emplace(art.frames.front().depth);
  }
  layers.try_emplace(room.enemyAssets.weapons.front().depth);
  layers.try_emplace(1); // objWeapon after objWeaponThrow settles.
  for (const auto& frames : room.deathFrames) {
    if (!frames.empty()) layers.try_emplace(frames.front().depth);
  }
  for (const auto& frames : room.executions) layers.try_emplace(frames.front().depth);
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
  resources.vertices = [device newBufferWithLength:vertexCapacity * sizeof(Vertex)
                                          options:MTLResourceStorageModeShared];
  NSError* error = nil;
  resources.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&error];
  if (!resources.vertices || !resources.residency) throw std::runtime_error("Could not allocate the walk render pass");
  [resources.residency addAllocation:resources.vertices];

  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxBufferBindCount = 1;
  descriptor.maxTextureBindCount = 1;
  const auto bind = [&](const SpriteDraw& draw, id<MTLTexture> texture) -> Resources::Quad {
    id<MTL4ArgumentTable> arguments = [device newArgumentTableWithDescriptor:descriptor error:&error];
    if (!arguments) throw std::runtime_error("Could not bind a walk texture");
    [arguments setAddress:resources.vertices.gpuAddress atIndex:0];
    [arguments setTexture:texture.gpuResourceID atIndex:0];
    [resources.residency addAllocation:texture];
    return {draw, {texture, arguments}};
  };

  // Cache the static scenery between dynamic depth layers.
  auto draw = room.scenery.draws.begin();
  auto clearColor = room.scenery.clearColor;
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
  lastLayer.depth = std::numeric_limits<int>::min();
  lastLayer.scenery = bind({}, renderStaticScene(foreground, device, queue, sprites, shadows));
  resources.layers.push_back(std::move(lastLayer));

  resources.doors.resize(room.doors.size());
  std::map<std::filesystem::path, id<MTLTexture>> doorTextures;
  for (std::size_t index = 0; index < room.doors.size(); ++index) {
    const auto& door = room.doors[index];
    if (!door.visible) continue;
    auto [texture, added] = doorTextures.try_emplace(door.draw.texture);
    if (added) texture->second = readTexture(device, door.draw.texture);
    resources.doors[index] = bind(door.draw, texture->second);
  }
  const auto bindActor = [&](const SpriteDraw& frame) {
    auto [texture, added] = resources.actorTextures.try_emplace(frame.texture);
    if (added) texture->second = bind(frame, readTexture(device, frame.texture));
  };
  if (room.stairs) bindActor(room.stairs->arrow);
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
    for (const auto& frame : room.enemyAssets.hoboLegs) bindActor(frame);
    for (const auto& frame : room.enemyAssets.hoboBash) bindActor(frame);
  }
  for (const auto& frame : room.bagWalk) bindActor(frame);
  for (const auto& frame : room.bagAttack) bindActor(frame);
  for (const auto& frame : room.bagExecution) bindActor(frame);
  for (const auto& frame : room.body) bindActor(frame);
  for (const auto& frame : room.legs) bindActor(frame);
  for (const auto& frames : room.armedWalks) for (const auto& frame : frames) bindActor(frame);
  for (const auto& frames : room.attacks) for (const auto& frame : frames) bindActor(frame);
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

void WalkRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const WalkSession& player, bool leaving) {
  auto& resources = *resources_;
  const auto& camera = player.camera();
  resources.frame.clear();
  resources.bindings.clear();
  resources.actorDraws.clear();
  player.appendRoomDraws(resources.actorDraws, leaving);
  player.appendEnemyDraws(resources.actorDraws);
  player.appendPlayerDraws(resources.actorDraws);
  std::ranges::stable_sort(resources.actorDraws, std::ranges::greater{}, &SpriteDraw::depth);
  auto actor = resources.actorDraws.begin();
  const auto append = [&](const Resources::Quad& quad, const SpriteDraw& pose) {
    appendQuad(resources.frame, pose, resources.view, quad.binding.texture, &camera);
    resources.bindings.push_back(quad.binding.arguments);
  };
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
      append(resources.actorTextures.at(actor->texture), *actor);
      ++actor;
    }
  }
  if (actor != resources.actorDraws.end()) throw std::runtime_error("A sprite depth is missing from the walk render layers");
  const auto bytes = resources.frame.size() * sizeof(Vertex);
  if (bytes > resources.vertices.length) {
    // Weapons can accumulate in a persistent room as the player carries them between floors.
    // MetalView has waited for the previous frame, so these bindings can be replaced.
    auto vertices = [resources.device newBufferWithLength:std::max(bytes, resources.vertices.length * 2)
                                                 options:MTLResourceStorageModeShared];
    if (!vertices) throw std::runtime_error("Could not grow the walk vertex buffer");
    const auto address = vertices.gpuAddress;
    for (const auto& layer : resources.layers) [layer.scenery.binding.arguments setAddress:address atIndex:0];
    for (const auto& door : resources.doors) [door.binding.arguments setAddress:address atIndex:0];
    for (const auto& [path, quad] : resources.actorTextures) [quad.binding.arguments setAddress:address atIndex:0];
    [resources.residency removeAllocation:resources.vertices];
    resources.vertices = vertices;
    [resources.residency addAllocation:vertices];
    [resources.residency commit];
  }
  std::memcpy(resources.vertices.contents, resources.frame.data(), bytes);

  [encoder setRenderPipelineState:resources.pipeline];
  for (std::size_t index = 0; index < resources.bindings.size(); ++index) {
    [encoder setArgumentTable:resources.bindings[index] atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:6];
  }
}

}
