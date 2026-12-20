#include "DecorationLoader.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/Angles.hpp"
#include "scene/Palette.hpp"
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <fmt/format.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <iterator>
#include <utility>

namespace oh::gmx {
namespace {

bool placeDanceFloor(const RoomInstance& instance, const RoomDraft& draft) {
  const auto& draw = instance.draw;
  const bool tile = instance.name == "objDanceFloor";
  const bool lamp = instance.name == "objDiscoLight";
  const bool spotlight = instance.name == "objSpotlight";
  if (!tile && !lamp && !spotlight && instance.name != "objDiscoLights") return false;
  if (!draft.room.danceFloor) draft.room.danceFloor.emplace();
  auto& floor = *draft.room.danceFloor;
  const auto placed = [&] {
    auto picture = draft.resources.animation(instance.sprite, draw.depth).front();
    picture.position = draw.position;
    return picture;
  };
  if (lamp) floor.lamps.push_back(placed());
  if (spotlight) {
    const auto* area = instance.placement.area();
    if (!area) throw RuntimeError("A spotlight needs an area");
    floor.spotlights.push_back({placed(), {static_cast<f32>(area->x()), static_cast<f32>(area->y()), static_cast<f32>(area->x() + area->width()),
                                           static_cast<f32>(area->y() + area->height())}});
  }
  if (!tile) return true;
  if (floor.tiles.empty()) {
    floor.patterns = draft.resources.animation(instance.sprite, draw.depth);
    floor.frame = draft.resources.animation("sprDanceFloorFrame", draw.depth);
    for (usize index = 0; index < floor.glow.size(); ++index) floor.glow[index] = draft.resources.animation(fmt::format("sprDanceFloorLight{}", index), draw.depth);
  }
  // Each tile starts at its own step. Five is prime to the eight steps of the pulse, so a tile never starts with the next one.
  floor.tiles.push_back({draw.position, static_cast<i32>(floor.tiles.size() * 5 % 8)});
  return true;
}

bool placePoolChair(const RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objPoolChair") return false;
  const auto& draw = instance.draw;
  // The room places the pool first. Half of the chair has to fit in at each side.
  const auto holds = [&](const CollisionBox& box) {
    return draw.position.x > box.left && draw.position.x < box.right && draw.position.y > box.top && draw.position.y < box.bottom;
  };
  const auto pool = std::ranges::find_if(draft.room.obstacles, holds);
  if (pool == draft.room.obstacles.end()) throw RuntimeError("A chair floats without a pool");
  auto chair = draft.placed(instance, instance.sprite, draw.depth).front();
  chair.rotation = 20;
  const Decoration::Drift drift{0.05F * directionVector(130), {pool->left + 24, pool->top + 24, pool->right - 23, pool->bottom - 23}};
  draft.room.decorations.push_back({.frames = {std::move(chair)}, .firstFrame = 0, .frameSpeed = 0, .drift = drift});
  return true;
}

bool placeSteam(const RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objSaunaSteam") return false;
  const auto& draw = instance.draw;
  auto clouds = draft.resources.animation(instance.sprite, draw.depth);
  for (auto& cloud : clouds) {
    cloud.position = draw.position;
    cloud.additive = true;
  }
  draft.room.steam = Steam{std::move(clouds)};
  return true;
}

bool placeBanner(const RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objBannerV") return false;
  draft.room.banners.push_back({draft.placed(instance, instance.sprite, instance.draw.depth), draft.maskBounds(instance)});
  return true;
}

bool placeArcadeLight(const RoomInstance& instance, const RoomDraft& draft) {
  if (!instance.name.starts_with("objArcadeLight")) return false;
  const auto& draw = instance.draw;
  // The lamps of the arcade run through all colors and swell a little. Their other picture darkens the rest of the room.
  constexpr usize colors = 204;
  constexpr f32 swells = 11;
  const auto pictures = draft.placed(instance, instance.sprite, draw.depth);
  std::vector<SpriteDraw> glow(colors, pictures.at(0));
  for (usize index = 0; index < colors; ++index) {
    const auto share = static_cast<f32>(index) / static_cast<f32>(colors);
    const auto value = (180 + 30 * gm::cosine(share * 360 * swells)) / 255;
    glow[index].additive = true;
    glow[index].color = gm::pack(gm::hue(share, 150.0F / 255) * value);
  }
  draft.room.decorations.push_back({std::move(glow), 0, 0.2F, std::nullopt});
  auto shade = pictures.at(1);
  shade.subtract = true;
  draft.room.decorations.push_back({{std::move(shade)}, 0, 0, std::nullopt});
  return true;
}

// An animation that looks like this instance, with its size and its color.
std::vector<SpriteDraw> tinted(const RoomInstance& instance, const RoomDraft& draft, std::string_view sprite) {
  auto frames = draft.placed(instance, sprite, instance.draw.depth);
  for (auto& frame : frames) {
    frame.scale = instance.draw.scale;
    frame.color = instance.draw.color;
  }
  return frames;
}

// Glass and lamps that change their color. Each frame of the long animation has its own one.
void addGlow(const RoomInstance& instance, const RoomDraft& draft, std::string_view sprite, usize count, std::invocable<f32> auto colorOf) {
  const auto pictures = tinted(instance, draft, sprite);
  std::vector<SpriteDraw> glow;
  for (usize index = 0; index < count; ++index) {
    auto& frame = glow.emplace_back(pictures[index % pictures.size()]);
    frame.additive = true;
    frame.color = colorOf(static_cast<f32>(index) / static_cast<f32>(count));
  }
  draft.room.decorations.push_back({std::move(glow), 0, 0.2F, std::nullopt});
}

void addTriangleLight(const RoomInstance& instance, const RoomDraft& draft) {
  const auto& draw = instance.draw;
  // A triangle of light with 35 degrees to each side. The fourth corner is as black as the two far ones.
  constexpr f32 length = 28;
  constexpr f32 turn = glm::radians(70.0F);
  const auto bright = gm::pack(glm::mix(gm::gray, gm::darkGray, 0.15F));
  constexpr u32 black = 0xff000000;
  SpriteDraw light{.texture = additiveTexture, .source = {0, 0, 1, 1}, .position = draw.position, .scale = {length, length * std::sin(turn)},
                   .rotation = draw.rotation + 35, .depth = draw.depth, .corners = std::array{bright, black, black, black},
                   .slant = length * std::cos(turn)};
  draft.room.decorations.push_back({{std::move(light)}, 0, 0, std::nullopt});
}

void addClosetLight(const RoomInstance& instance, const RoomDraft& draft) {
  // A light runs through all colors in eight and a half seconds.
  constexpr usize colors = 102;
  for (const bool glow : {false, true}) {
    const auto picture = glow ? tinted(instance, draft, "sprClosetGlow").front() : tinted(instance, draft, instance.sprite).at(1);
    std::vector<SpriteDraw> frames(colors, picture);
    for (usize index = 0; index < colors; ++index) {
      frames[index].color = gm::pack(gm::hue(static_cast<f32>(index) / static_cast<f32>(colors)));
      frames[index].additive = glow;
    }
    draft.room.decorations.push_back({std::move(frames), 0, 0.2F, std::nullopt});
  }
}

void addProjectorLight(const RoomInstance& instance, const RoomDraft& draft) {
  // It darkens the room around the ray of the projector, and each picture is a little different.
  const auto pictures = tinted(instance, draft, instance.sprite);
  constexpr usize flickers = 60;
  std::vector<SpriteDraw> frames;
  for (usize index = 0; index < flickers; ++index) {
    auto& frame = frames.emplace_back(pictures[index % pictures.size()]);
    frame.subtract = true;
    frame.color = gm::pack(gm::white * (1 - 0.05F * std::fmod(static_cast<f32>(index) * 0.618F, 1.0F)));
  }
  draft.room.decorations.push_back({std::move(frames), 0, 1, std::nullopt});
}

// What shines on furniture or turns above it. The furniture itself stays in the scenery.
void addLights(const RoomInstance& instance, const RoomDraft& draft) {
  const auto neon = [](f32 share) { return gm::pack(glm::mix(gm::fuchsia, gm::aqua, 0.5F + 0.5F * gm::cosine(share * 360))); };
  if (instance.name == "objBarRegister") addGlow(instance, draft, "sprBarRegisterGlow", 144, neon);
  if (instance.name == "objBarShelf") addGlow(instance, draft, "sprBarShelfGlow", 144, neon);
  if (instance.name == "objPornLight") addTriangleLight(instance, draft);
  if (instance.name == "objPeterCloset") addClosetLight(instance, draft);
  if (instance.name == "objSurveillanceCamera") {
    auto camera = tinted(instance, draft, "sprCamera").front();
    camera.position += 5.0F * directionVector(instance.draw.rotation);
    draft.room.decorations.push_back({{std::move(camera)}, 0, 0, std::nullopt, 0, static_cast<i32>(draft.room.decorations.size()) * 137});
  }
}

// Some people and some water do more than to repeat their pictures.
void rearrange(std::vector<SpriteDraw>& frames, const RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name.starts_with("objSewerWater")) {
    for (auto& frame : frames) frame.color = 0x99ffffff;
  }
  if (instance.name == "objNigelScream") {
    // He screams once in ten seconds and talks in between.
    const auto talk = tinted(instance, draft, "sprNigelTalk");
    while (frames.size() < 90) frames.push_back(talk[frames.size() % talk.size()]);
  }
  if (instance.name == "objMCDate") {
    const auto pictures = frames;
    for (i32 round = 1; round < 4; ++round) std::ranges::copy(pictures, std::back_inserter(frames));
  }
  if (instance.name == "objEirik") {
    const auto pictures = std::exchange(frames, {});
    for (const i32 index : {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 1}) {
      frames.push_back(pictures[static_cast<usize>(index)]);
    }
  }
}

// Glass, light and grates in front of a decoration.
void addCover(const RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name == "objPizzaDisplay") {
    auto glass = draft.room.decorations.back().frames.front();
    draft.resources.setSprite(glass, "sprPizzaGlass", 0);
    glass.color = 0x80ffffff;
    draft.room.decorations.push_back({{std::move(glass)}, 0, 0.2F, std::nullopt});
  }
  // The grate of the pipe hides the beginning of the water.
  if (instance.name == "objSewerFall1" || instance.name == "objSewerFall2") {
    draft.room.decorations.push_back({{tinted(instance, draft, instance.object.sprite).front()}, 0, 0, std::nullopt});
  }
  if (instance.name == "objClawMachine") {
    auto glass = tinted(instance, draft, "sprClawMachineGlass").front();
    glass.color = 0x4cffffff;
    draft.room.decorations.push_back({{std::move(glass)}, 0, 0, std::nullopt});
  }
  if (instance.name == "objJukebox") {
    addGlow(instance, draft, "sprJukeboxGlow", 408, [](f32 share) { return gm::pack(gm::hue(share * 8)); });
    auto glass = tinted(instance, draft, "sprJukeGlass");
    glass.front().color = 0x40ffffff;
    draft.room.decorations.push_back({{std::move(glass.front())}, 0, 0, std::nullopt});
  }
  if (instance.name == "objNeonSign") {
    auto glow = draft.placed(instance, "sprSignGlow", instance.draw.depth);
    for (auto& frame : glow) frame.additive = true;
    draft.room.decorations.push_back({std::move(glow), 0, 0.2F, std::nullopt});
  }
}

}

bool placeShow(const RoomInstance& instance, const RoomDraft& draft) {
  if (placeDanceFloor(instance, draft) || placePoolChair(instance, draft) || placeSteam(instance, draft)) return true;
  return withBiker(draft.room.id) && (placeBanner(instance, draft) || placeArcadeLight(instance, draft));
}

bool placeDecoration(const RoomInstance& instance, const RoomDraft& draft) {
  if (!instance.visible) return false;
  addLights(instance, draft);
  if (instance.name == "objSecretSewerShadow" || instance.name == "objSewerShadow") {
    auto shade = tinted(instance, draft, instance.sprite).front();
    shade.subtract = true;
    draft.room.decorations.push_back({{std::move(shade)}, 0, 0, std::nullopt});
    return true;
  }
  if (instance.name == "objProjectorLight") {
    addProjectorLight(instance, draft);
    return true;
  }
  if (instance.frameSpeed == 0) return false;
  auto frames = tinted(instance, draft, instance.sprite);
  if (frames.empty()) return false;
  rearrange(frames, instance, draft);
  draft.room.decorations.push_back({std::move(frames), instance.frame, instance.frameSpeed, instance.shadow, instance.pause});
  if (instance.name == "objBrandon") draft.room.decorations.back().smokes = true;
  addCover(instance, draft);
  return true;
}

}
