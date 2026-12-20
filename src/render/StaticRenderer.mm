#include "StaticRenderer.hpp"

#include "TextureAtlas.hpp"

#include "ShaderTypes.h"
#include "errors/RuntimeError.hpp"
#include "scene/PauseMenu.hpp"
#include "scene/ScreenFade.hpp"
#include "scene/WalkSession.hpp"

#import <ImageIO/ImageIO.h>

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

namespace oh {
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

glm::vec2 origin(PixelRect rectangle) { return {rectangle.x, rectangle.y}; }
glm::vec2 size(PixelRect rectangle) { return {rectangle.width, rectangle.height}; }

// The color between the corners of the whole sprite, because the visible part has its corners further inside.
simd_float4 blendCorners(const std::array<u32, 4>& colors, glm::vec2 share) {
  const auto across = [&](usize left) { return rgba(colors[left]) * (1 - share.x) + rgba(colors[left + 1]) * share.x; };
  return across(0) * (1 - share.y) + across(2) * share.y;
}

// Appends two triangles with the visible part of an image.
void appendQuad(std::vector<SpriteVertex>& vertices, const SpriteDraw& draw, glm::vec2 viewOrigin, glm::vec2 viewSize,
                const gmx::AtlasImage& image, const FollowCamera* follow = nullptr) {
  auto source = draw.source;
  if (!source.width && !source.height) source = {0, 0, image.size.x, image.size.y};
  if (source.width <= 0 || source.height <= 0 || source.x < 0 || source.y < 0 ||
      source.x > image.size.x - source.width || source.y > image.size.y - source.height) {
    throw RuntimeError("GMX source rectangle exceeds its texture: {}", draw.texture.string());
  }
  const glm::ivec2 sourceStart(source.x, source.y);
  const glm::ivec2 sourceSize(source.width, source.height);
  const auto& place = image.place;
  const auto start = glm::max(sourceStart, image.offset);
  const auto end = glm::min(sourceStart + sourceSize, image.offset + glm::ivec2(place.width, place.height));
  if (start.x >= end.x || start.y >= end.y) {
    // Every sprite has six vertices, so the renderers can count them.
    vertices.resize(vertices.size() + 6);
    return;
  }
  const auto inSource = glm::vec2(start - sourceStart);
  const auto inLayer = glm::vec2(glm::ivec2(place.x, place.y) + start - image.offset);
  const auto visible = glm::vec2(end - start);

  const auto radians = glm::radians(draw.rotation);
  const auto cosine = std::cos(radians);
  const auto sine = std::sin(radians);
  const glm::mat2 rotation(cosine, -sine, sine, cosine);
  const auto viewRotation = follow ? follow->rotation() : glm::mat2(1);
  const auto tint = rgba(draw.color);
  constexpr std::array corners{glm::vec2{0, 0}, glm::vec2{1, 0}, glm::vec2{0, 1},
                               glm::vec2{0, 1}, glm::vec2{1, 0}, glm::vec2{1, 1}};
  for (const auto corner : corners) {
    const auto pixel = inSource + corner * visible;
    // The share of the whole source, from (0, 0) to (1, 1).
    const auto share = pixel / glm::vec2(sourceSize);
    const glm::vec2 lean{(1 - share.x) * share.y * draw.slant, 0};
    const auto world = draw.position + rotation * ((pixel - draw.origin) * draw.scale + lean);
    const auto view = follow ? viewRotation * (world - follow->center) + viewSize * 0.5F
                             : world - viewOrigin;
    const auto blend = draw.gradient ? draw.gradient->horizontal ? share.x : share.y : 0.0F;
    const auto color = draw.corners ? blendCorners(*draw.corners, share) : blend == 0 ? tint : blend == 1 ? rgba(draw.gradient->endColor)
                                                      : tint + (rgba(draw.gradient->endColor) - tint) * blend;
    const auto texel = inLayer + corner * visible;
    vertices.push_back({
        {view.x * 2 / viewSize.x - 1, 1 - view.y * 2 / viewSize.y},
        {texel.x, texel.y},
        color,
        draw.additive ? 0.0F : 1.0F,
        image.layer,
        draw.white ? 1.0F : 0.0F,
        draw.surface || (draw.subtract && !draw.texture.empty()) ? 1.0F : 0.0F
    });
  }
}

// Appends a sprite with its image from the atlas.
void appendSprite(std::vector<SpriteVertex>& vertices, const SpriteDraw& draw, glm::vec2 viewOrigin, glm::vec2 viewSize,
                  const TextureAtlas& atlas, const FollowCamera* follow = nullptr) {
  const auto& image = atlas.image(draw.texture);
  if (!draw.texture.empty()) {
    appendQuad(vertices, draw, viewOrigin, viewSize, image, follow);
    return;
  }
  // A draw without an image is a rectangle of its source size, filled with its color. Every corner takes the same white pixel.
  const gmx::AtlasImage blank{image.layer, {0, 0, draw.source.width, draw.source.height}, {0, 0}, {draw.source.width, draw.source.height}};
  const auto first = vertices.size();
  appendQuad(vertices, draw, viewOrigin, viewSize, blank, follow);
  for (auto& vertex : std::span(vertices).subspan(first)) {
    vertex.texel = {static_cast<f32>(image.place.x) + 0.5F, static_cast<f32>(image.place.y) + 0.5F};
  }
}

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
    const auto center = rgba(vignette.centerColor);
    const auto edge = [&](usize segment) {
      const auto angle = glm::radians(360.0F * static_cast<f32>(segment) / static_cast<f32>(segments));
      return SpriteVertex{{std::cos(angle) * radius.x, std::sin(angle) * radius.y}, {}, color, 1, 0, 0, 0};
    };
    for (usize segment = 0; segment < segments; ++segment) {
      vertices.push_back({{}, {}, center, 1, 0, 0, 0});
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
  } else if (blend == BlendMode::StraightAlpha || blend == BlendMode::StraightAdditive) {
    // GameMaker blends the alpha of a surface with the same factors as its colors.
    const auto kept = blend == BlendMode::StraightAlpha ? MTLBlendFactorOneMinusSourceAlpha : MTLBlendFactorOne;
    color.blendingState = MTL4BlendStateEnabled;
    color.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
    color.destinationRGBBlendFactor = kept;
    color.sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
    color.destinationAlphaBlendFactor = kept;
  }

  NSError* error = nil;
  id<MTLRenderPipelineState> state = [compiler newRenderPipelineStateWithDescriptor:descriptor
      compilerTaskOptions:nil error:&error];
  if (!state) throw RuntimeError("Could not create the Metal 4 pipeline: {}", error.localizedDescription.UTF8String);
  return state;
}

namespace {

// Draws each scene into its layer of the target, all in one submission.
void renderScenes(std::span<const GmxScene> scenes, id<MTLTexture> target, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                  id<MTLRenderPipelineState> shadows) {
  id<MTLDevice> device = atlas.device();
  std::vector<SpriteVertex> vertices;
  for (const auto& scene : scenes) {
    for (const auto& draw : scene.draws) {
      appendSprite(vertices, draw, origin(scene.camera), size(scene.camera), atlas);
    }
  }
  id<MTLResidencySet> resources = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  if (!resources) throw RuntimeError("Could not create the residency set of a static scene");
  [resources addAllocation:target];
  id<MTLBuffer> buffer = nil;
  if (!vertices.empty()) {
    buffer = [device newBufferWithBytes:vertices.data() length:vertices.size() * sizeof(SpriteVertex)
                               options:MTLResourceStorageModeShared];
    if (!buffer) throw RuntimeError("Could not allocate the vertices of a static scene");
    [resources addAllocation:buffer];
    [atlas.arguments() setAddress:buffer.gpuAddress atIndex:0];
  }
  [resources commit];

  id<MTL4CommandAllocator> allocator = [device newCommandAllocator];
  id<MTL4CommandBuffer> commands = [device newCommandBuffer];
  id<MTLSharedEvent> finished = [device newSharedEvent];
  if (!allocator || !commands || !finished) throw RuntimeError("Could not create the submission of a static scene");

  [commands beginCommandBufferWithAllocator:allocator];
  [commands useResidencySet:resources];
  usize first = 0;
  for (usize layer = 0; layer < scenes.size(); ++layer) {
    const auto& scene = scenes[layer];
    auto* pass = [MTL4RenderPassDescriptor new];
    auto* attachment = pass.colorAttachments[0];
    attachment.texture = target;
    attachment.slice = layer;
    attachment.loadAction = MTLLoadActionClear;
    attachment.storeAction = MTLStoreActionStore;
    const auto clear = rgba(scene.clearColor);
    attachment.clearColor = MTLClearColorMake(clear.x, clear.y, clear.z, clear.w);
    id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw RuntimeError("Could not begin the pass of a static scene");
    [encoder setArgumentTable:atlas.arguments() atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    for (usize start = 0; start < scene.draws.size();) {
      const bool subtract = scene.draws[start].subtract;
      auto end = start + 1;
      while (end < scene.draws.size() && scene.draws[end].subtract == subtract) ++end;
      [encoder setRenderPipelineState:subtract ? shadows : sprites];
      [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:(first + start) * 6 vertexCount:(end - start) * 6];
      start = end;
    }
    first += scene.draws.size();
    [encoder endEncoding];
  }
  [commands endCommandBuffer];
  id<MTL4CommandBuffer> list[] = {commands};
  [atlas.queue() commit:list count:1];
  [atlas.queue() signalEvent:finished value:1];
  if (![finished waitUntilSignaledValue:1 timeoutMS:3000]) throw RuntimeError("Rendering of a static scene timed out");
}

id<MTLTexture> makeSceneTexture(id<MTLDevice> device, PixelRect camera, MTLTextureType type, usize layers) {
  auto* descriptor = [MTLTextureDescriptor new];
  descriptor.textureType = type;
  descriptor.pixelFormat = scenePixelFormat;
  descriptor.width = static_cast<NSUInteger>(camera.width);
  descriptor.height = static_cast<NSUInteger>(camera.height);
  descriptor.arrayLength = layers;
  descriptor.storageMode = MTLStorageModeShared;
  descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) throw RuntimeError("Could not allocate the texture of a static scene");
  texture.label = @"GMX logical frame";
  return texture;
}

}

id<MTLTexture> renderStaticScene(const GmxScene& scene, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                                 id<MTLRenderPipelineState> shadows) {
  id<MTLTexture> picture = makeSceneTexture(atlas.device(), scene.camera, MTLTextureType2D, 1);
  renderScenes({&scene, 1}, picture, atlas, sprites, shadows);
  return picture;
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

ScanlineRenderer::ScanlineRenderer(const ScanlineArt& art, const TextureAtlas& atlas, id<MTLRenderPipelineState> pipeline)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  id<MTLDevice> device = atlas.device();
  state.queue = atlas.queue();
  state.pipeline = pipeline;
  state.tile = atlas.copy(art.tile.texture);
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

  Darkness darkness;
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

DarknessRenderer::DarknessRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline, Darkness darkness)
    : resources_(std::make_unique<Resources>()) {
  auto& state = *resources_;
  state.darkness = darkness;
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

void DarknessRenderer::encode(id<MTL4RenderCommandEncoder> encoder, std::span<const ViewLight> lights, std::span<const ViewBeam> beams,
                              glm::vec2 view, FrameTime time) {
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
  // objSequence12Light paints less white for the dream in the coma.
  const auto level = ((state.darkness == Darkness::Coma ? 200 : 250) + 5 * state.base) / 255;
  const auto saturation = (5 - 5 * state.base) / 255;
  const bool night = state.darkness != Darkness::Dusk;
  // objDiscoLights fills its surface with c_gray.
  constexpr f32 dusk = 128.0F / 255;
  uniforms.base = night ? simd_float4{level * (1 - saturation), level * (1 - saturation * 0.65F), level, 1} : simd_float4{dusk, dusk, dusk, 1};
  uniforms.view = {view.x, view.y};
  uniforms.lightCount = static_cast<u32>(std::min<usize>(lights.size(), darknessLights));
  for (usize index = 0; index < uniforms.lightCount; ++index) {
    const auto& light = lights[index];
    const auto flicker = state.flicker[index];
    const auto color = light.person || light.steady ? light.color : light.color * (0.9F + 0.1F * flicker);
    const auto radius = light.steady ? light.radius : light.person ? light.radius + 4 * flicker : light.radius * (1 + 0.1F * flicker);
    uniforms.lights[index] = {{color.r, color.g, color.b, 1}, {light.edge.r, light.edge.g, light.edge.b, 1}, {light.position.x, light.position.y}, radius};
  }
  uniforms.beamCount = static_cast<u32>(std::min<usize>(beams.size(), darknessBeams));
  for (usize index = 0; index < uniforms.beamCount; ++index) {
    const auto& beam = beams[index];
    auto& target = uniforms.beams[index];
    target.color = {beam.color.r, beam.color.g, beam.color.b, 1};
    target.end = {beam.end.r, beam.end.g, beam.end.b, 1};
    for (usize corner = 0; corner < beam.corners.size(); ++corner) target.corners[corner] = {beam.corners[corner].x, beam.corners[corner].y};
  }
  uniforms.speckCount = night ? darknessSpecks : 0;
  for (usize index = 0; index < uniforms.speckCount; ++index) {
    const auto& speck = state.specks[index];
    uniforms.specks[index] = {{1, 1, 1, 1}, {0, 0, 0, 1}, {speck.position.x - 16, speck.position.y - 16}, speck.size + 0.5F * state.twinkle[index]};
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

struct DizzinessRenderer::Resources {
  static constexpr usize stride = 256;
  static_assert(sizeof(DizzinessUniforms) <= stride);

  id<MTLDevice> device;
  id<MTL4CommandQueue> queue;
  id<MTLRenderPipelineState> pipeline;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  // A frame in flight must not lose its picture to the next one.
  std::array<id<MTLTexture>, maxFramesInFlight> pictures;
  id<MTL4ArgumentTable> arguments;
};

DizzinessRenderer::DizzinessRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline)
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
  if (!state.uniforms || !state.residency || !state.arguments) throw RuntimeError("Could not bind the picture of a dizzy player");
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [queue addResidencySet:state.residency];
}

DizzinessRenderer::~DizzinessRenderer() {
  [resources_->queue removeResidencySet:resources_->residency];
}

id<MTLTexture> DizzinessRenderer::picture(glm::uvec2 size, usize slot) {
  auto& state = *resources_;
  auto& picture = state.pictures.at(slot);
  if (picture && picture.width == size.x && picture.height == size.y) return picture;
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat
      width:size.x height:size.y mipmapped:NO];
  descriptor.storageMode = MTLStorageModePrivate;
  descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
  id<MTLTexture> next = [state.device newTextureWithDescriptor:descriptor];
  if (!next) throw RuntimeError("Could not allocate the picture of a dizzy player");
  next.label = @"Dizzy room";
  if (picture) [state.residency removeAllocation:picture];
  [state.residency addAllocation:next];
  [state.residency commit];
  picture = next;
  return picture;
}

void DizzinessRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const DizzyView& look, glm::vec2 view, usize slot) {
  auto& state = *resources_;
  const auto offset = slot * Resources::stride;
  DizzinessUniforms uniforms{};
  static_assert(std::tuple_size_v<decltype(DizzyView::ghosts)> == dizzinessGhosts);
  for (usize index = 0; index < look.ghosts.size(); ++index) {
    const auto& ghost = look.ghosts[index];
    uniforms.colors[index] = {ghost.color.r, ghost.color.g, ghost.color.b, 1};
    uniforms.offsets[index] = {ghost.offset.x / view.x, ghost.offset.y / view.y};
  }
  uniforms.strength = std::min(0.5F, look.dizziness * 0.4F);
  uniforms.glow = look.dizziness * 0.5F;
  uniforms.glowRadius = 0.75F;
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  [state.arguments setTexture:state.pictures.at(slot).gpuResourceID atIndex:0];
  // The picture comes from an earlier pass of the same submission. Metal 4 does not track that.
  [encoder barrierAfterQueueStages:MTLStageFragment beforeStages:MTLStageFragment visibilityOptions:MTL4VisibilityOptionDevice];
  [encoder setRenderPipelineState:state.pipeline];
  [encoder setArgumentTable:state.arguments atStages:MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
}

struct TrailRenderer::Resources {
  // Constants must start at a multiple of 256 bytes. Each frame has one for each pass over the two pictures and one for the scene.
  static constexpr usize stride = (sizeof(TrailUniforms) + 255) / 256 * 256;
  static constexpr usize passes = 3;

  const TextureAtlas& atlas;
  id<MTLRenderPipelineState> sprites;
  id<MTLRenderPipelineState> straight;
  id<MTLRenderPipelineState> additive;
  id<MTLResidencySet> residency;
  id<MTLBuffer> uniforms;
  FrameVertices vertices;
  std::vector<SpriteVertex> frame;
  // The picture, and the copy of it that it is drawn from.
  std::array<id<MTLTexture>, 2> pictures;
  std::array<id<MTL4ArgumentTable>, 2> arguments;
  std::optional<u64> step;
};

TrailRenderer::TrailRenderer(const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> straight, id<MTLRenderPipelineState> additive)
    : resources_(new Resources{.atlas = atlas, .sprites = sprites, .straight = straight, .additive = additive}) {
  auto& state = *resources_;
  id<MTLDevice> device = atlas.device();
  state.uniforms = [device newBufferWithLength:maxFramesInFlight * Resources::passes * Resources::stride options:MTLResourceStorageModeShared];
  state.residency = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  if (!state.uniforms || !state.residency) throw RuntimeError("Could not allocate the resources of a picture trail");
  state.vertices = FrameVertices(device, state.residency);
  [state.residency addAllocation:state.uniforms];
  [state.residency commit];
  [atlas.queue() addResidencySet:state.residency];
}

TrailRenderer::~TrailRenderer() {
  [resources_->atlas.queue() removeResidencySet:resources_->residency];
}

void TrailRenderer::advance(id<MTL4CommandBuffer> commands, const PictureTrail& trail, usize slot) {
  auto& state = *resources_;
  const bool first = !state.pictures[0];
  if (!first && state.step == trail.step) return;
  state.step = trail.step;
  if (first) {
    for (usize index = 0; index < state.pictures.size(); ++index) {
      auto* descriptor = [MTLTextureDescriptor new];
      descriptor.textureType = MTLTextureType2DArray;
      descriptor.pixelFormat = scenePixelFormat;
      descriptor.width = static_cast<NSUInteger>(trail.size.x);
      descriptor.height = static_cast<NSUInteger>(trail.size.y);
      descriptor.storageMode = MTLStorageModePrivate;
      descriptor.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
      id<MTLTexture> picture = [state.atlas.device() newTextureWithDescriptor:descriptor];
      if (!picture) throw RuntimeError("Could not allocate a picture trail");
      [state.residency addAllocation:picture];
      state.pictures[index] = picture;
      state.arguments[index] = makeSpriteArguments(state.atlas.device(), picture);
    }
    [state.residency commit];
  }

  const auto begin = [&](usize target, MTLLoadAction load, f64 alpha) {
    auto* pass = [MTL4RenderPassDescriptor new];
    auto* color = pass.colorAttachments[0];
    color.texture = state.pictures[target];
    color.loadAction = load;
    color.storeAction = MTLStoreActionStore;
    color.clearColor = MTLClearColorMake(0, 0, 0, alpha);
    id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw RuntimeError("Could not encode a picture trail");
    // Metal 4 does not track that this pass reads what the one before has drawn.
    [encoder barrierAfterQueueStages:MTLStageFragment beforeStages:MTLStageFragment visibilityOptions:MTL4VisibilityOptionDevice];
    return encoder;
  };
  const auto size = glm::vec2(trail.size);
  const auto draw = [&](id<MTL4RenderCommandEncoder> encoder, usize source, id<MTLRenderPipelineState> pipeline, usize pass, f32 scale, f32 alpha) {
    const TrailUniforms uniforms{{1, 1, 1, alpha}, {size.x, size.y}, scale, 0};
    const auto offset = (slot * Resources::passes + pass) * Resources::stride;
    std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
    [state.arguments[source] setAddress:state.uniforms.gpuAddress + offset atIndex:0];
    [encoder setRenderPipelineState:pipeline];
    [encoder setArgumentTable:state.arguments[source] atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
  };

  // The copy keeps what the picture does not cover.
  id<MTL4RenderCommandEncoder> copy = begin(1, first ? MTLLoadActionClear : MTLLoadActionLoad, 0);
  if (!first) draw(copy, 0, state.straight, 0, 1, 0.998F);
  [copy endEncoding];

  id<MTL4RenderCommandEncoder> next = begin(0, MTLLoadActionClear, 0.1);
  state.frame.clear();
  for (const auto& sprite : trail.draws) appendSprite(state.frame, sprite, {0, 0}, size, state.atlas);
  if (!state.frame.empty()) {
    [state.atlas.arguments() setAddress:state.vertices.upload(state.frame, slot) atIndex:0];
    [next setRenderPipelineState:state.sprites];
    [next setArgumentTable:state.atlas.arguments() atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [next drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:state.frame.size()];
  }
  draw(next, 1, state.additive, 1, 1.02F, 1);
  [next endEncoding];
}

void TrailRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const PictureTrail& trail, glm::vec2 viewSize, usize slot) {
  auto& state = *resources_;
  if (!state.pictures[0]) return;
  const TrailUniforms uniforms{rgba(trail.color), {viewSize.x, viewSize.y}, 1, glm::radians(trail.angle)};
  const auto offset = (slot * Resources::passes + 2) * Resources::stride;
  std::memcpy(static_cast<std::byte*>(state.uniforms.contents) + offset, &uniforms, sizeof(uniforms));
  [state.arguments[0] setAddress:state.uniforms.gpuAddress + offset atIndex:0];
  [encoder barrierAfterQueueStages:MTLStageFragment beforeStages:MTLStageFragment visibilityOptions:MTL4VisibilityOptionDevice];
  [encoder setRenderPipelineState:state.additive];
  [encoder setArgumentTable:state.arguments[0] atStages:MTLRenderStageVertex | MTLRenderStageFragment];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6];
}

struct SceneRenderer::Resources {
  const TextureAtlas& atlas;
  id<MTLRenderPipelineState> sprites;
  id<MTLRenderPipelineState> shadows;
  id<MTLResidencySet> residency;
  FrameVertices vertices;
  std::vector<SpriteVertex> frame;
  VignetteFlicker vignette;
};

SceneRenderer::SceneRenderer(const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows)
    : resources_(new Resources{.atlas = atlas, .sprites = sprites, .shadows = shadows}) {
  auto& state = *resources_;
  state.residency = [atlas.device() newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  if (!state.residency) throw RuntimeError("Could not allocate the scene renderer resources");
  state.vertices = FrameVertices(atlas.device(), state.residency);
  [atlas.queue() addResidencySet:state.residency];
}

SceneRenderer::~SceneRenderer() {
  [resources_->atlas.queue() removeResidencySet:resources_->residency];
}

void SceneRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const GmxScene& scene, FrameTime time, TrailRenderer* trail) {
  auto& state = *resources_;
  const auto spriteVertices = (scene.draws.size() + 1) * 6;
  const auto vignetteVertices = scene.vignette ? VignetteFlicker::vertexCount : 0;
  state.frame.clear();
  state.frame.reserve(spriteVertices + vignetteVertices);
  const auto add = [&](const SpriteDraw& draw) {
    appendSprite(state.frame, draw, origin(scene.camera), size(scene.camera), state.atlas);
  };
  const SpriteDraw backdrop{{}, {0, 0, 1, 1}, {}, {},
                            {static_cast<f32>(scene.camera.width), static_cast<f32>(scene.camera.height)},
                            0, scene.clearColor};
  add(backdrop);
  for (const auto& draw : scene.draws) add(draw);
  if (scene.vignette) state.vignette.append(state.frame, *scene.vignette, time.step);
  const auto address = state.vertices.upload(state.frame, time.slot);

  [state.atlas.arguments() setAddress:address atIndex:0];
  [encoder setArgumentTable:state.atlas.arguments() atStages:MTLRenderStageVertex | MTLRenderStageFragment];
  // The backdrop comes first, so each sprite is one place behind its index.
  const auto subtracts = [&](usize quad) { return quad > 0 && scene.draws[quad - 1].subtract; };
  const auto quads = scene.draws.size() + 1;
  const auto trailPlace = trail && scene.trail ? scene.trail->place + 1 : quads;
  for (usize index = 0; index < quads;) {
    if (index == trailPlace) {
      trail->encode(encoder, *scene.trail, size(scene.camera), time.slot);
      [encoder setArgumentTable:state.atlas.arguments() atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    }
    auto end = index + 1;
    while (end < quads && end != trailPlace && subtracts(end) == subtracts(index)) ++end;
    [encoder setRenderPipelineState:subtracts(index) ? state.shadows : state.sprites];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:(end - index) * 6];
    index = end;
  }
  if (scene.vignette) {
    [encoder setRenderPipelineState:state.shadows];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:spriteVertices vertexCount:vignetteVertices];
  }
}

struct WalkRenderer::Resources {
  struct Layer {
    // The picture of the scenery. Empty between two depths without scenery.
    std::optional<gmx::AtlasImage> scenery;
    std::vector<usize> doors;
    i32 depth = 0;
  };

  const TextureAtlas& atlas;
  id<MTLRenderPipelineState> pipeline;
  id<MTLRenderPipelineState> subtract;
  VignetteFlicker vignette;
  VignetteFlicker gloom;
  FrameVertices vertices;
  id<MTLResidencySet> residency;
  std::vector<Layer> layers;
  // One array texture with the pictures of all layers.
  id<MTLTexture> scenery;
  id<MTL4ArgumentTable> sceneryArguments;
  std::vector<SpriteDraw> doors;
  // The pictures of the doors after a card has opened them.
  std::vector<std::filesystem::path> openDoors;
  std::vector<SpriteDraw> actorDraws;
  std::vector<SpriteVertex> frame;
  struct Binding {
    id<MTL4ArgumentTable> table;
    bool subtract = false;
    bool operator==(const Binding&) const = default;
  };
  std::vector<Binding> bindings;
  std::unique_ptr<DarknessRenderer> darkness;
  std::unique_ptr<DizzinessRenderer> dizziness;
  // The room is in a picture of its own already.
  bool prepared = false;
  // The quads of the room come first, then the interface and the vignette.
  usize roomQuads = 0;
  // The banners that stay bright over the darkness of Oscar begin here.
  usize darkQuads = 0;
  usize spriteVertices = 0;
  MTLGPUAddress address = 0;
};

WalkRenderer::WalkRenderer(const WalkRoom& room, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                           id<MTLRenderPipelineState> shadows, id<MTLRenderPipelineState> darkness, id<MTLRenderPipelineState> dizziness)
    : resources_(new Resources{.atlas = atlas, .pipeline = sprites, .subtract = shadows}) {
  auto& resources = *resources_;
  id<MTLDevice> device = atlas.device();
  id<MTL4CommandQueue> queue = atlas.queue();
  if (!room.lights.empty() || room.danceFloor) {
    resources.darkness = std::make_unique<DarknessRenderer>(device, queue, darkness, room.danceFloor ? Darkness::Dusk : room.coma ? Darkness::Coma : Darkness::Night);
  }
  if (room.hospital && dizziness) resources.dizziness = std::make_unique<DizzinessRenderer>(device, queue, dizziness);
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
  for (const auto& weapon : room.weapons) layers.try_emplace(weapon.depth);
  for (const auto& weapon : room.randomWeapons) layers.try_emplace(weapon.depth);
  for (const auto& frames : room.deathFrames) {
    if (!frames.empty()) layers.try_emplace(frames.front().depth);
  }
  for (const auto& frames : room.executions) {
    if (!frames.empty()) layers.try_emplace(frames.front().depth);
  }
  layers.try_emplace(room.bullet.front().depth);
  layers.try_emplace(room.shields[weaponSlot(WeaponKind::Pistol)].walk.front().depth);
  if (room.shop) layers.try_emplace(room.shop->clerk.front().depth);
  if (room.deadTable) layers.try_emplace(room.deadTable->frames.front().depth);
  if (room.home) {
    layers.try_emplace(room.home->machineOff.depth);
    layers.try_emplace(room.home->arrow.front().depth);
    if (!room.home->openBox.empty()) layers.try_emplace(room.home->box.depth);
    for (const auto& paper : room.home->papers) layers.try_emplace(paper.sheet.depth);
  }
  if (room.producer) {
    const auto& art = *room.producer;
    for (const auto* draw : {&art.idle, &art.chair, &art.jacket, &art.gate, &art.corpse, &art.walk.front(), &art.shot.front(), &art.finish.front(),
                             &art.girl.front(), &art.carry.front()}) layers.try_emplace(draw->depth);
  }
  if (room.bomb) {
    const auto& art = *room.bomb;
    for (const auto* draw : {&art.flames.front(), &art.smoke.front(), &art.carrier.front(), &art.remains.front(), &art.crater, &art.tinker.front(),
                             &art.tinkerBody, &art.guard, &art.guardBody, &art.cables, &art.brokenCables.front(), &art.window,
                             &art.brokenWindow.front(), &art.leaf.front()}) layers.try_emplace(draw->depth);
  }
  if (room.hatch) {
    layers.try_emplace(room.hatch->climb.front().depth);
    if (room.hatch->down) {
      layers.try_emplace(room.hatch->arrow.depth);
      if (room.hatch->covered()) {
        layers.try_emplace(room.hatch->grate.depth);
        layers.try_emplace(room.hatch->open.front().depth);
      }
    }
  }
  for (const auto& elevator : room.elevators) layers.try_emplace(elevator.floor.depth);
  if (room.telephone) {
    layers.try_emplace(room.telephone->frames.front().depth);
    layers.try_emplace(room.telephone->arrow.depth);
  }
  if (room.golfBag) {
    layers.try_emplace(room.golfBag->frames.front().depth);
    layers.try_emplace(room.golfBag->arrow.depth);
  }
  if (room.biker) {
    const auto& art = *room.biker;
    for (const auto* draw : {&art.walk.front(), &art.pry.front(), &art.rise.front(), &art.crawl.front(), &art.finish.front(), &art.cleaver, &art.arrow}) layers.try_emplace(draw->depth);
  }
  if (room.delusion) {
    layers.try_emplace(room.delusion->corpse.front().depth);
    layers.try_emplace(room.delusion->stranger.front().depth);
  }
  if (room.danceFloor) {
    const auto& floor = *room.danceFloor;
    if (!floor.patterns.empty()) layers.try_emplace(floor.patterns.front().depth);
    for (const auto& lamp : floor.lamps) layers.try_emplace(lamp.depth);
    for (const auto& light : floor.spotlights) layers.try_emplace(light.lamp.depth);
  }
  if (room.raid) {
    const auto& art = *room.raid;
    for (const auto& vehicle : art.vehicles) layers.try_emplace(vehicle.draw.depth);
    for (const auto& window : art.windows) layers.try_emplace(window.whole.depth);
    if (!art.sign.empty()) layers.try_emplace(art.sign.front().depth);
  }
  if (room.steam) layers.try_emplace(room.steam->clouds.front().depth);
  if (room.van) {
    const auto& art = *room.van;
    for (const auto* draw : {&art.top, &art.floor, &art.bottle.front(), &art.burst.front(), &art.burningWalk.front(), &art.burnt.front(), &art.leaf.front(),
                             &art.pillars.front(), &art.walk.front(), &art.kneel.front(), &art.corpse}) layers.try_emplace(draw->depth);
  }
  if (room.rider) {
    const auto& art = *room.rider;
    for (const auto* draw : {&art.slit.front(), &art.chop.front(), &art.stomp.front(), &art.knife}) layers.try_emplace(draw->depth);
  }
  if (room.bike) layers.try_emplace(room.bike->pose.depth);
  if (room.bar) {
    layers.try_emplace(room.bar->shake.front().depth);
    layers.try_emplace(room.bar->keeper.front().depth);
  }
  if (room.hideout) layers.try_emplace(room.hideout->calm.front().depth);
  if (room.phoneRaid) {
    const auto& art = *room.phoneRaid;
    for (const auto* draw : {&art.looks.front().walk.front(), &art.stabbed.front()}) layers.try_emplace(draw->depth);
    if (const auto& office = art.office) {
      for (const auto* draw : {&office->bag.front(), &office->arrow, &office->computer.front(), &office->kick.front(), &office->walk.front(), &office->stomped.front()}) layers.try_emplace(draw->depth);
    }
  }
  if (room.cleaner) layers.try_emplace(room.cleaner->mop.depth);
  if (room.terminal) {
    layers.try_emplace(room.terminal->typing.front().depth);
    layers.try_emplace(room.terminal->arrow.depth);
  }
  if (room.janitors) {
    for (const auto* frames : {&room.janitors->walk, &room.janitors->fall, &room.janitors->finish}) layers.try_emplace(frames->front().depth);
  }
  if (!room.banners.empty()) layers.try_emplace(room.banners.front().frames.front().depth);
  if (room.murderer) layers.try_emplace(room.murderer->sitting.depth);
  if (room.coma) {
    for (const auto* frames : {&room.coma->speaker, &room.coma->walk}) layers.try_emplace(frames->front().depth);
  }
  if (room.hospital) {
    const auto& art = *room.hospital;
    for (const auto* draw : {&art.walk.front(), &art.doctorWalk.front(), &art.policeRead.front()}) layers.try_emplace(draw->depth);
    if (art.keycard) layers.try_emplace(art.keycard->card.depth);
    if (art.exit) layers.try_emplace(art.exit->frames.front().depth);
    if (art.talk) layers.try_emplace(art.talk->doctor.front().depth);
    if (art.window) {
      for (const auto* draw : {&art.window->window, &art.window->casement.front(), &art.window->walk.front()}) layers.try_emplace(draw->depth);
    }
  }
  if (room.owner) {
    for (const auto* draw : {&room.owner->fall.front(), &room.owner->finish.front(), &room.owner->corpse}) layers.try_emplace(draw->depth);
  }
  if (!room.detectors.empty()) layers.try_emplace(room.detectors.front().gate.depth);
  if (room.prison) {
    const auto& art = *room.prison;
    for (const auto* draw : {&art.keys, &art.files, &art.walk.front(), &art.beaten, &art.strangle.front(), &art.dead.front(), &art.arrow, &room.doors[art.door].draw}) layers.try_emplace(draw->depth);
  }
  if (room.wardrobe) {
    const auto& art = *room.wardrobe;
    if (art.tape) layers.try_emplace(art.tape->whole.depth);
    if (art.hasClothes()) {
      for (const auto* draw : {&art.arrow, &art.trousers, &art.jacket}) layers.try_emplace(draw->depth);
    }
  }
  if (const auto& art = room.hall) {
    for (const auto* draw : {&art->idle.front(), &art->chair, &art->sit.front(), &art->walk.front(), &art->bite.front(), &art->dead.front(), &art->guard.front(), &art->guardCrawl.front(),
                             &art->choke.front(), &art->bash.front(), &art->knife, &art->phone.front(), &art->arrow, &art->glimmer.front()}) layers.try_emplace(draw->depth);
  }
  if (const auto& art = room.balcony) {
    for (const auto* draw : {&art->talk.front(), &art->smoke.front(), &art->photo.front().front()}) layers.try_emplace(draw->depth);
  }
  if (room.lastGun) layers.try_emplace(room.lastGun->gun.depth);
  if (room.axeCase) layers.try_emplace(room.axeCase->frames.front().depth);
  if (room.ledge) {
    const auto& ledge = *room.ledge;
    for (const auto* draw : {&ledge.window, &ledge.casement.front(), &ledge.walk.front()}) layers.try_emplace(draw->depth);
  }
  if (room.crocodile) layers.try_emplace(room.crocodile->talk.front().depth);
  for (const auto& find : room.hiddenMasks) layers.try_emplace(find.head.depth);
  if (room.speaker) layers.try_emplace(room.speaker->frames.front().depth);
  for (const auto& tank : room.aquariums) {
    for (const auto* frames : {&tank.intact, &tank.broken, &tank.water}) layers.try_emplace(frames->front().depth);
  }
  if (!room.glass.empty()) {
    layers.try_emplace(room.glass.front().intact.depth);
    if (const auto& crushed = room.glass.front().crushed) layers.try_emplace(crushed->depth);
  }
  if (!room.stairs.empty()) layers.try_emplace(room.stairs.front().arrow.depth);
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

  // Cache the static scenery between dynamic depth layers.
  std::vector<GmxScene> sceneries;
  auto draw = room.scenery.draws.begin();
  // The gradient shows through the gaps between the tiles.
  auto clearColor = room.gradient ? 0U : room.scenery.clearColor;
  for (auto& [depth, layer] : layers) {
    auto& scenery = sceneries.emplace_back(room.scenery.camera, clearColor);
    while (draw != room.scenery.draws.end() && draw->depth >= depth) {
      scenery.draws.push_back(*draw++);
    }
    layer.depth = depth;
    resources.layers.push_back(std::move(layer));
    clearColor = 0;
  }
  sceneries.push_back({room.scenery.camera, 0, {draw, room.scenery.draws.end()}});
  resources.layers.push_back({.depth = std::numeric_limits<i32>::min()});
  // A layer without scenery would cover the whole view with transparent pixels in every frame.
  std::vector<usize> visible;
  std::vector<GmxScene> pictures;
  for (usize index = 0; index < sceneries.size(); ++index) {
    if (sceneries[index].draws.empty() && sceneries[index].clearColor == 0) continue;
    visible.push_back(index);
    pictures.push_back(std::move(sceneries[index]));
  }
  const auto& camera = room.scenery.camera;
  resources.scenery = makeSceneTexture(device, camera, MTLTextureType2DArray, std::max<usize>(pictures.size(), 1));
  renderScenes(pictures, resources.scenery, atlas, sprites, shadows);
  resources.sceneryArguments = makeSpriteArguments(device, resources.scenery);
  [resources.residency addAllocation:resources.scenery];
  for (usize index = 0; index < visible.size(); ++index) {
    resources.layers[visible[index]].scenery = gmx::AtlasImage{static_cast<u32>(index), {0, 0, camera.width, camera.height}, {0, 0}, {camera.width, camera.height}};
  }

  for (const auto& door : room.doors) {
    resources.doors.push_back(door.draw);
    resources.openDoors.push_back(door.openTexture);
  }
  [resources.residency commit];
  [queue addResidencySet:resources.residency];
}

WalkRenderer::~WalkRenderer() {
  [resources_->atlas.queue() removeResidencySet:resources_->residency];
}

void WalkRenderer::build(const WalkSession& player, bool leaving, glm::vec2 viewSize, std::optional<glm::vec2> cursor, f32 fade, FrameTime time) {
  auto& resources = *resources_;
  const auto& camera = player.camera();
  resources.frame.clear();
  resources.bindings.clear();
  resources.actorDraws.clear();
  const auto append = [&](const SpriteDraw& pose) {
    appendSprite(resources.frame, pose, {}, viewSize, resources.atlas, &camera);
    resources.bindings.push_back({resources.atlas.arguments(), pose.subtract});
  };
  // The interface does not turn with the room.
  const auto appendFlat = [&](const SpriteDraw& draw) {
    appendSprite(resources.frame, draw, {}, viewSize, resources.atlas);
    resources.bindings.push_back({resources.atlas.arguments(), draw.subtract});
  };
  player.appendBackgroundDraws(resources.actorDraws, viewSize);
  for (const auto& draw : resources.actorDraws) append(draw);
  resources.actorDraws.clear();
  player.appendRoomDraws(resources.actorDraws, leaving);
  player.appendEnemyDraws(resources.actorDraws);
  player.appendPlayerDraws(resources.actorDraws);
  std::ranges::stable_sort(resources.actorDraws, std::ranges::greater{}, &SpriteDraw::depth);
  auto actor = resources.actorDraws.begin();
  for (const auto& layer : resources.layers) {
    if (layer.scenery) {
      appendQuad(resources.frame, {}, {}, viewSize, *layer.scenery, &camera);
      resources.bindings.push_back({resources.sceneryArguments});
    }
    for (const auto index : layer.doors) {
      const auto& door = resources.doors[index];
      if (player.doors()[index].destroyed) continue;
      auto pose = door;
      pose.rotation = player.doors()[index].angle;
      if (player.doors()[index].unlocked && !resources.openDoors[index].empty()) pose.texture = resources.openDoors[index];
      auto shadow = pose;
      shadow.position += glm::vec2(2, 3);
      shadow.color = 0x80000000;
      append(shadow);
      append(pose);
    }
    while (actor != resources.actorDraws.end() && actor->depth == layer.depth) {
      append(*actor);
      ++actor;
    }
  }
  if (actor != resources.actorDraws.end()) throw RuntimeError("A sprite depth is missing from the walk render layers");
  // Weapons can accumulate in a persistent room as the player carries them between floors, so the frame can grow.
  // Points and the interface stay bright in a dark room.
  resources.roomQuads = resources.bindings.size();
  resources.actorDraws.clear();
  player.appendPopupDraws(resources.actorDraws);
  for (const auto& draw : resources.actorDraws) append(draw);
  resources.actorDraws.clear();
  player.appendHudDraws(resources.actorDraws, viewSize, cursor);
  for (const auto& draw : resources.actorDraws) appendFlat(draw);
  if (fade != 0) {
    appendSprite(resources.frame, screenFade(fade, viewSize), {}, viewSize, resources.atlas);
    resources.bindings.push_back({resources.atlas.arguments(), true});
  }
  resources.actorDraws.clear();
  player.appendDateDraws(resources.actorDraws, viewSize);
  for (const auto& draw : resources.actorDraws) appendFlat(draw);
  // The darkness of Oscar lies over the interface, but a banner stays bright.
  resources.darkQuads = resources.bindings.size();
  const auto gloom = player.gloom();
  if (gloom) {
    resources.actorDraws.clear();
    player.appendBannerDraws(resources.actorDraws, viewSize);
    for (const auto& draw : resources.actorDraws) appendFlat(draw);
  }
  resources.spriteVertices = resources.frame.size();
  if (gloom) resources.gloom.append(resources.frame, *gloom, time.step);
  // objEffector draws this circle last. It stretches with the window, like the edges it darkens.
  resources.vignette.append(resources.frame, viewVignette, time.step);
  resources.address = resources.vertices.upload(resources.frame, time.slot);
}

void WalkRenderer::encodeQuads(id<MTL4RenderCommandEncoder> encoder, usize first, usize last) const {
  const auto& resources = *resources_;
  for (usize index = first; index < last;) {
    const auto [table, subtract] = resources.bindings[index];
    auto end = index + 1;
    while (end < last && resources.bindings[end] == resources.bindings[index]) ++end;
    [encoder setRenderPipelineState:subtract ? resources.subtract : resources.pipeline];
    // Metal copies the table at each draw, so frames in flight can share it.
    [table setAddress:resources.address atIndex:0];
    [encoder setArgumentTable:table atStages:MTLRenderStageVertex | MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:index * 6 vertexCount:(end - index) * 6];
    index = end;
  }
}

void WalkRenderer::prepare(id<MTL4CommandBuffer> commands, glm::uvec2 pixels, const WalkSession& player, bool leaving, glm::vec2 viewSize,
                           std::optional<glm::vec2> cursor, f32 fade, FrameTime time) {
  auto& resources = *resources_;
  resources.prepared = false;
  if (!resources.dizziness || !player.dizzyView()) return;
  build(player, leaving, viewSize, cursor, fade, time);
  auto* pass = [MTL4RenderPassDescriptor new];
  auto* color = pass.colorAttachments[0];
  color.texture = resources.dizziness->picture(pixels, time.slot);
  color.loadAction = MTLLoadActionClear;
  color.storeAction = MTLStoreActionStore;
  color.clearColor = MTLClearColorMake(0, 0, 0, 1);
  id<MTL4RenderCommandEncoder> encoder = [commands renderCommandEncoderWithDescriptor:pass];
  if (!encoder) throw RuntimeError("Could not encode the picture of a dizzy player");
  encodeQuads(encoder, 0, resources.roomQuads);
  [encoder endEncoding];
  resources.prepared = true;
}

void WalkRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const WalkSession& player, bool leaving, glm::vec2 viewSize,
                          std::optional<glm::vec2> cursor, f32 fade, FrameTime time) {
  auto& resources = *resources_;
  if (std::exchange(resources.prepared, false)) {
    resources.dizziness->encode(encoder, *player.dizzyView(), viewSize, time.slot);
  } else {
    build(player, leaving, viewSize, cursor, fade, time);
    encodeQuads(encoder, 0, resources.roomQuads);
  }
  if (resources.darkness) resources.darkness->encode(encoder, player.viewLights(viewSize), player.viewBeams(viewSize), viewSize, time);
  encodeQuads(encoder, resources.roomQuads, resources.darkQuads);
  // Without an interface, the arguments of the darkness or of the dizzy picture are still set. The shader of the vignette
  // reads the atlas, and a texture that is not there can hang the GPU.
  id<MTL4ArgumentTable> arguments = resources.atlas.arguments();
  [arguments setAddress:resources.address atIndex:0];
  [encoder setArgumentTable:arguments atStages:MTLRenderStageVertex | MTLRenderStageFragment];
  [encoder setRenderPipelineState:resources.subtract];
  [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:resources.spriteVertices vertexCount:resources.frame.size() - resources.spriteVertices];
  encodeQuads(encoder, resources.darkQuads, resources.bindings.size());
}

}
