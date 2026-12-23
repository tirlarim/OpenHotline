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

// The option that rewinds what a boss has already said before his fight.
inline void rewindOpenings(GameRun& run, bool rewinds = true) {
  Settings settings;
  settings.skipBossTalk = rewinds;
  run.setSettings(settings);
}

// Waits for the noise that takes the place of an opening and lets it pass. Nobody speaks, and nobody can act meanwhile.
inline void expectRewind(GameRun& run, i32 limit = 300) {
  for (i32 tick = 0; tick < limit && !run.player().rewinding(); ++tick) run.step({});
  ASSERT_TRUE(run.player().rewinding());
  const auto place = run.player().position();
  i32 steps = 0;
  isize sounds = 0;
  for (; steps < 100 && run.player().rewinding(); ++steps) {
    EXPECT_TRUE(run.noisy());
    EXPECT_TRUE(run.player().talking());
    EXPECT_FALSE(run.player().conversation());
    std::vector<SpriteDraw> draws;
    run.player().appendHudDraws(draws, {480, 270}, glm::vec2(0));
    EXPECT_TRUE(std::ranges::any_of(draws, [](const SpriteDraw& draw) { return draw.texture.string().starts_with("sprNoise_"); }));
    run.step({.movement = {1, 0}, .attackPressed = true});
    sounds += std::ranges::count(run.sounds(), Sound::Noise);
  }
  EXPECT_NEAR(steps, 24, 1) << "Some bosses have their turn before the talk and some after it";
  EXPECT_EQ(sounds, 1);
  EXPECT_EQ(run.player().position(), place);
  EXPECT_FALSE(run.player().dead());
  run.step({});
  EXPECT_FALSE(run.noisy()) << "The fight begins with a clear picture";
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

// The only enemy lies knocked out at this place with his head in this direction, and the player stands over him.
inline RoomSession overVictim(const Room& room, glm::vec2 place, f32 direction, WeaponKind weapon = WeaponKind::None) {
  auto state = movementSession(room, place).state();
  auto& victim = state.enemies.front();
  victim = spawnEnemy({EnemyKind::Stationary, place, direction}, state.random);
  victim.knockedOut = true;
  victim.weapon = WeaponKind::None;
  victim.recovery = 2'000;
  victim.frame = 1;
  return RoomSession(room, place, std::move(state), {weapon});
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

// The furniture that stands still, by the start of its sprite and without the shadows.
inline std::vector<SpriteDraw> furnitureDraws(const Room& room, std::string_view sprite) {
  auto draws = room.scenery.draws;
  std::erase_if(draws, [&](const SpriteDraw& draw) { return !draw.texture.string().starts_with(sprite) || draw.color != 0xffffffff; });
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
