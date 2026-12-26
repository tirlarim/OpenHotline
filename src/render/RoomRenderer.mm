#include "RoomRenderer.hpp"
#include "DarknessRenderer.hpp"
#include "DizzinessRenderer.hpp"
#include "FrameVertices.hpp"
#include "SpriteQuads.hpp"
#include "StaticScene.hpp"
#include "TextureAtlas.hpp"
#include "VignetteFlicker.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/RoomSession.hpp"
#include "scene/ScreenFade.hpp"
#include <algorithm>
#include <filesystem>
#include <limits>
#include <map>
#include <utility>
#include <vector>

namespace oh {

struct RoomRenderer::Resources {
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

RoomRenderer::RoomRenderer(const Room& room, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                           id<MTLRenderPipelineState> shadows, id<MTLRenderPipelineState> darkness, id<MTLRenderPipelineState> dizziness)
    : resources_(new Resources{.atlas = atlas, .pipeline = sprites, .subtract = shadows}) {
  auto& resources = *resources_;
  id<MTLDevice> device = atlas.device();
  if (!room.lights.empty() || room.danceFloor) {
    resources.darkness = std::make_unique<DarknessRenderer>(device, darkness, room.danceFloor ? Darkness::Dusk : room.darkness);
  }
  if (room.dizzy && dizziness) resources.dizziness = std::make_unique<DizzinessRenderer>(device, dizziness);
  std::map<i32, Resources::Layer, std::greater<>> layers;
  for (const auto depth : room.depths) layers.try_emplace(depth);
  for (usize index = 0; index < room.doors.size(); ++index) {
    const auto& door = room.doors[index];
    if (door.visible) layers[door.draw.depth].doors.push_back(index);
  }
  // Reserve space for the starting actors, their shadows and weapons.
  const auto carCapacity = room.car ? 2u : 0u;
  const auto actorCapacity = 6 * room.enemies.size() + 13 + 32 * room.scenes.size() + carCapacity;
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
}

RoomRenderer::~RoomRenderer() = default;

void RoomRenderer::use(id<MTL4CommandBuffer> commands) const {
  [commands useResidencySet:resources_->residency];
  if (resources_->darkness) resources_->darkness->use(commands);
  if (resources_->dizziness) resources_->dizziness->use(commands);
}

void RoomRenderer::build(const RoomSession& player, bool leaving, glm::vec2 viewSize, std::optional<glm::vec2> cursor, f32 fade, FrameTime time) {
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
    // LayerTests.cpp checks that every depth has a layer of its own. Without one, a picture only lies over the next scenery.
    while (actor != resources.actorDraws.end() && actor->depth >= layer.depth) {
      append(*actor);
      ++actor;
    }
  }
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

void RoomRenderer::encodeQuads(id<MTL4RenderCommandEncoder> encoder, usize first, usize last) const {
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

void RoomRenderer::prepare(id<MTL4CommandBuffer> commands, glm::uvec2 pixels, const RoomSession& player, bool leaving, glm::vec2 viewSize,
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

void RoomRenderer::encode(id<MTL4RenderCommandEncoder> encoder, const RoomSession& player, bool leaving, glm::vec2 viewSize,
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
