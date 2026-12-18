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

struct WalkRenderer::Resources {
  struct Quad {
    SpriteDraw draw;
    TextureBinding binding;
  };

  struct Layer {
    Quad scenery;
    std::vector<std::size_t> doors;
    int depth = 0;
    bool player = false;
  };

  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLBuffer> vertices;
  id<MTLResidencySet> residency;
  PixelRect view;
  std::vector<Layer> layers;
  std::vector<Quad> doors;
  std::vector<Quad> body;
  std::vector<Quad> legs;
  std::map<std::filesystem::path, Quad> enemyTextures;
  std::vector<SpriteDraw> enemyDraws;
  std::vector<Vertex> frame;
  std::vector<id<MTL4ArgumentTable>> bindings;
};

WalkRenderer::WalkRenderer(const WalkRoom& room, id<MTLDevice> device, id<MTL4CommandQueue> queue,
                           id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows)
    : resources_(std::make_unique<Resources>()) {
  auto& resources = *resources_;
  resources.view = room.view;
  resources.pipeline = sprites;
  std::map<int, Resources::Layer, std::greater<>> layers;
  layers[room.body.front().depth].player = true;
  for (std::size_t index = 0; index < room.doors.size(); ++index) {
    const auto& door = room.doors[index];
    if (door.visible) layers[door.draw.depth].doors.push_back(index);
  }
  if (!room.enemies.empty()) {
    for (const auto& art : room.enemyAssets.actors) {
      if (!art.frames.empty()) layers.try_emplace(art.frames.front().depth);
    }
    layers.try_emplace(room.enemyAssets.weapons.front().depth);
    layers.try_emplace(1); // objWeapon after objWeaponThrow settles.
    for (const auto& frames : room.deathFrames) {
      if (!frames.empty()) layers.try_emplace(frames.front().depth);
    }
  }
  const auto enemyCapacity = 6 * room.enemies.size(); // Body, legs and at most one dropped weapon per enemy, with shadows.
  const auto quadCapacity = layers.size() + 3 + 2 * room.doors.size() + enemyCapacity;
  const auto vertexCapacity = 6 * quadCapacity;
  resources.frame.reserve(vertexCapacity);
  resources.bindings.reserve(quadCapacity);
  resources.enemyDraws.reserve(enemyCapacity);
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
  for (const auto& frame : room.body) resources.body.push_back(bind(frame, readTexture(device, frame.texture)));
  for (const auto& frame : room.legs) resources.legs.push_back(bind(frame, readTexture(device, frame.texture)));
  for (const auto& frame : resources.legs) resources.enemyTextures.try_emplace(frame.draw.texture, frame);
  const auto bindEnemy = [&](const SpriteDraw& frame) {
    auto [texture, added] = resources.enemyTextures.try_emplace(frame.texture);
    if (added) texture->second = bind(frame, readTexture(device, frame.texture));
  };
  for (const auto& art : room.enemyAssets.actors) {
    for (const auto& frame : art.frames) bindEnemy(frame);
  }
  for (const auto& frame : room.enemyAssets.legs) bindEnemy(frame);
  for (const auto& frame : room.enemyAssets.weapons) bindEnemy(frame);
  for (const auto& frames : room.deathFrames) {
    for (const auto& frame : frames) bindEnemy(frame);
  }
  [resources.residency commit];
  [queue addResidencySet:resources.residency];
  resources.queue = queue;
}

WalkRenderer::~WalkRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

void WalkRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const WalkSession& player) {
  auto& resources = *resources_;
  const auto& legs = resources.legs[player.legsFrame()];
  const auto& body = resources.body[player.bodyFrame()];
  const auto& camera = player.camera();
  resources.frame.clear();
  resources.bindings.clear();
  resources.enemyDraws.clear();
  player.appendEnemyDraws(resources.enemyDraws);
  auto enemy = resources.enemyDraws.begin();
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
    while (enemy != resources.enemyDraws.end() && enemy->depth == layer.depth) {
      append(resources.enemyTextures.at(enemy->texture), *enemy);
      ++enemy;
    }
    if (layer.player && !player.dead()) {
      auto pose = legs.draw;
      pose.position = player.position();
      pose.rotation = player.strideDirection();
      append(legs, pose);
      pose = body.draw;
      pose.position = player.position();
      pose.rotation = player.facing();
      append(body, pose);
    }
  }
  if (resources.frame.size() * sizeof(Vertex) > resources.vertices.length || enemy != resources.enemyDraws.end()) {
    throw std::runtime_error("Dynamic sprite count or depth exceeds the walk render layers");
  }
  std::memcpy(resources.vertices.contents, resources.frame.data(), resources.frame.size() * sizeof(Vertex));

  [encoder setRenderPipelineState:resources.pipeline];
  for (std::size_t index = 0; index < resources.bindings.size(); ++index) {
    [encoder setArgumentTable:resources.bindings[index] atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:6];
  }
}

}
