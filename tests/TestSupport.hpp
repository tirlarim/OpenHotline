#pragma once
#include "errors/RuntimeError.hpp"
#include "scene/Texts.hpp"
#include "scene/Trials.hpp"
#include <types/types.h>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <filesystem>
#include <memory>
#include <ranges>
#include <set>

namespace oh::test {

class GameTest : public testing::Test {
protected:
  const std::filesystem::path rooms{OPENHOTLINE_TEST_ROOMS};

  void SetUp() override {
    if (!std::filesystem::is_directory(rooms)) GTEST_SKIP() << "Missing game resources at " << rooms;
    loadTexts(rooms.parent_path(), "en");
  }
};

inline void walk(RoomSession& player, glm::vec2 direction, i32 steps) {
  for (i32 i = 0; i < steps; ++i) player.step({direction});
}

inline void walkTo(GameRun& run, glm::vec2 direction, f32 coordinate) {
  for (i32 tick = 0; tick < 170; ++tick) {
    const auto position = run.player().position();
    const f32 distance = direction.x != 0 ? (coordinate - position.x) * direction.x :
                                            (coordinate - position.y) * direction.y;
    if (distance < 2) break;
    run.step({.movement = direction});
  }
  for (i32 tick = 0; tick < 6; ++tick) run.step({});
}

// Clicks through everything that somebody says to the player.
inline void finishConversation(GameRun& run) {
  for (i32 tick = 0; tick < 200 && run.player().talking(); ++tick) run.step({.attackPressed = true});
  EXPECT_FALSE(run.player().talking());
}

// The mouse position that points at a place in the room. It is relative to the player.
inline glm::vec2 cursorOver(const RoomSession& player, glm::vec2 target) {
  return target - player.position() - player.cursorLean();
}

// Where a place in the room appears in the view, from its center.
inline glm::vec2 viewOffset(const RoomSession& player, glm::vec2 place) {
  return player.camera().rotation() * (place - player.camera().center);
}

inline RoomSession movementSession(const Room& room, glm::vec2 position) {
  RoomSession initial(room, position);
  auto state = initial.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  return RoomSession(room, position, std::move(state));
}

inline bool overlaps(const Room& room, glm::vec2 player) {
  const auto& mask = room.playerMask;
  for (const auto& solid : room.obstacles) {
    if (player.x + mask.left < solid.right && player.x + mask.right > solid.left &&
        player.y + mask.top < solid.bottom && player.y + mask.bottom > solid.top) return true;
  }
  return false;
}

inline usize doorAt(const Room& room, glm::vec2 hinge) {
  for (usize index = 0; index < room.doors.size(); ++index) {
    if (room.doors[index].draw.position == hinge) return index;
  }
  throw RuntimeError("Missing GMX door at its Create event position");
}

// What the room draws from the sprites whose names start like this.
inline std::vector<SpriteDraw> roomDraws(const RoomSession& session, std::string_view sprite) {
  std::vector<SpriteDraw> draws;
  session.appendRoomDraws(draws, false);
  std::erase_if(draws, [&](const SpriteDraw& draw) { return !draw.texture.filename().string().starts_with(sprite); });
  return draws;
}

// The file name of the player's body sprite, which lies under the mask.
inline std::string bodySprite(const RoomSession& player) {
  std::vector<SpriteDraw> draws;
  player.appendPlayerDraws(draws);
  for (const auto& draw : draws | std::views::reverse) {
    const auto name = draw.texture.filename().string();
    if (!name.starts_with("sprMasks_")) return name;
  }
  return {};
}

// The line is not wider than the narrowest view, and the font itself has all its letters.
inline void expectFits(const Font& font, std::string_view line) {
  EXPECT_LE(textWidth(font, line), 480) << line;
  for (auto rest = line; !rest.empty();) EXPECT_TRUE(font.glyphs.contains(takeLetter(rest))) << line;
}

}
