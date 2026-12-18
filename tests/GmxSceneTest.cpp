#include "scene/GmxScene.hpp"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>

int main(int argc, char* argv[]) {
  if (argc != 2) return 2;
  try {
    const auto scene = openhotline::loadGmxScene(argv[1]);
    const auto [x, y, width, height] = scene.camera;
    const auto croppedTile = std::ranges::find_if(scene.draws, [](const auto& draw) {
      return draw.texture.filename() == "bgWallAtlas.png" && draw.source.x == 16 && draw.source.width == 16;
    });
    const auto rotated = std::ranges::find_if(scene.draws, [](const auto& draw) {
      return draw.texture.filename() == "cabinet_0.png" && draw.rotation == 90 &&
             draw.origin.x == 14 && draw.origin.y == 27 && draw.color == 0xffe3ffff;
    });
    const bool ok = x == 16 && y == 16 && width == 352 && height == 224 && scene.draws.size() > 3 &&
        scene.draws.front().texture.filename() == "bgFloor.png" &&
        scene.draws.back().texture.filename() == "field_0.png" && scene.draws.back().color == 0xd0ffffff &&
        croppedTile != scene.draws.end() && rotated != scene.draws.end() &&
        std::ranges::is_sorted(scene.draws, std::ranges::greater{}, &openhotline::SpriteDraw::depth) &&
        std::ranges::all_of(scene.draws, [](const auto& draw) { return std::filesystem::is_regular_file(draw.texture); });
    if (ok) return 0;
    std::fprintf(stderr, "GMX fixture camera, texture paths, tile crop, instance transform, or depth order did not match\n");
  } catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
  }
  return 1;
}
