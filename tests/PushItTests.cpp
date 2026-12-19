#include "MissionBot.hpp"

#include "scene/Angles.hpp"

namespace openhotline::test {
namespace {

TEST_F(MetroTest, RufusSurvivesOneBullet) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  constexpr glm::vec2 place{160, 230};
  for (u32 seed = 0; seed < 20; ++seed) {
    // The bullets arrive one after another.
    const auto survives = [&](i32 bullets) {
      auto state = movementSession(room, place).state();
      state.random.seed(seed);
      for (i32 index = 1; index <= bullets; ++index) {
        const auto origin = place + glm::vec2(32 * index, 0);
        state.bullets.push_back({origin, origin, origin, 180, 16, true});
      }
      WalkSession player(room, place, std::move(state));
      player.wearMask(rufusMask);
      for (i32 tick = 0; tick < 12; ++tick) player.step({});
      EXPECT_TRUE(player.state().bullets.empty());
      return !player.dead();
    };
    EXPECT_TRUE(survives(1));
    EXPECT_FALSE(survives(2));
  }
}

class ClubTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (IsSkipped()) return;
    entrance = loadWalkRoom(rooms / "rmHouse3Downstairs.room");
    basement = loadWalkRoom(rooms / "rmHouse3Basement.room");
    upstairs = loadWalkRoom(rooms / "rmHouse3Upstairs.room");
  }

  static usize count(const WalkRoom& room, EnemyKind kind) {
    return static_cast<usize>(std::ranges::count(room.enemies, kind, &EnemySpawn::kind));
  }

  // A room where only one enemy is left, with the player at this offset from him.
  static WalkSession meet(const WalkRoom& room, EnemyKind kind, glm::vec2 offset, u32 seed = 1) {
    auto state = WalkSession(room, room.spawn).state();
    state.random.seed(seed);
    glm::vec2 place{0, 0};
    for (auto& enemy : state.enemies) {
      enemy.active = enemy.kind == kind && place == glm::vec2(0);
      if (enemy.active) place = enemy.position;
    }
    return {room, place + offset, std::move(state)};
  }

  static const EnemyState& only(const WalkSession& player) {
    return *std::ranges::find(player.state().enemies, true, &EnemyState::active);
  }

  WalkRoom entrance;
  WalkRoom basement;
  WalkRoom upstairs;
};

TEST_F(ClubTest, HasGuestsOnThreeFloors) {
  EXPECT_EQ(entrance.id, RoomId::ClubEntrance);
  EXPECT_EQ(entrance.enemies.size(), 10u);
  EXPECT_EQ(count(entrance, EnemyKind::Drinking), 1u);
  EXPECT_EQ(count(entrance, EnemyKind::Sitting), 1u);
  EXPECT_EQ(count(entrance, EnemyKind::Sentry), 3u);
  EXPECT_EQ(count(entrance, EnemyKind::Dog), 2u);
  EXPECT_EQ(basement.id, RoomId::ClubBasement);
  EXPECT_EQ(basement.enemies.size(), 7u);
  EXPECT_EQ(count(basement, EnemyKind::Drinking), 1u);
  EXPECT_EQ(upstairs.id, RoomId::ClubUpstairs);
  EXPECT_EQ(upstairs.enemies.size(), 11u);
  EXPECT_EQ(count(upstairs, EnemyKind::Phoning), 1u);
  ASSERT_TRUE(basement.token);
  EXPECT_EQ(basement.token->letter, chapterInfo(Chapter::PushIt).letter);
}

TEST_F(ClubTest, DrinkerTakesASipNowAndThen) {
  auto player = meet(basement, EnemyKind::Drinking, {220, -200});
  i32 sips = 0;
  for (i32 tick = 0; tick < 1'000; ++tick) {
    const auto frame = only(player).frame;
    player.step({});
    ASSERT_EQ(only(player).sprite(), EnemySprite::Drinking) << "He does not see the player";
    if (only(player).frame < frame) ++sips;
  }
  EXPECT_GE(sips, 3);
  EXPECT_LE(sips, 5);
}

TEST_F(ClubTest, DrinkerGetsUpWithAWeapon) {
  std::set<EnemyKind> kinds;
  for (u32 seed = 1; seed <= 12; ++seed) {
    auto player = meet(basement, EnemyKind::Drinking, {60, 0}, seed);
    player.setInvulnerable(true);
    bool rises = false;
    for (i32 tick = 0; tick < 60 && only(player).kind == EnemyKind::Drinking; ++tick) {
      player.step({});
      rises |= only(player).sprite() == EnemySprite::Rise;
    }
    EXPECT_TRUE(rises);
    EXPECT_TRUE(only(player).alerted());
    EXPECT_NE(only(player).weapon, WeaponKind::None);
    kinds.insert(only(player).kind);
  }
  EXPECT_EQ(kinds, (std::set{EnemyKind::Gunman, EnemyKind::Stationary}));
}

TEST_F(ClubTest, ManWithThePhoneDropsItAndDrawsAGun) {
  for (u32 seed = 1; seed <= 12; ++seed) {
    auto player = meet(upstairs, EnemyKind::Phoning, {0, 60}, seed);
    player.setInvulnerable(true);
    EXPECT_EQ(only(player).sprite(), EnemySprite::Phoning);
    const auto phones = [&] { return std::ranges::count(player.state().effects.stains, EffectSprite::CellPhone, &Effect::sprite); };
    EXPECT_EQ(phones(), 0);
    for (i32 tick = 0; tick < 40; ++tick) player.step({});
    EXPECT_EQ(only(player).kind, EnemyKind::Gunman);
    EXPECT_TRUE(isGun(only(player).weapon));
    ASSERT_EQ(phones(), 1) << "It stays on the floor";
    EXPECT_FALSE(roomDraws(player, "sprCellPhone_").empty());
  }
}

TEST_F(ClubTest, TilesOfTheDanceFloorChangeTheirColors) {
  ASSERT_TRUE(entrance.danceFloor && basement.danceFloor);
  EXPECT_FALSE(upstairs.danceFloor);
  EXPECT_EQ(entrance.danceFloor->tiles.size(), 25u);
  EXPECT_EQ(basement.danceFloor->tiles.size(), 151u);
  WalkSession player(entrance, entrance.spawn);
  const auto tiles = roomDraws(player, "sprDanceFloor_");
  EXPECT_EQ(tiles.size(), 25u);
  EXPECT_EQ(roomDraws(player, "sprDanceFloorFrame_").size(), 25u);
  EXPECT_EQ(roomDraws(player, "sprDanceFloorLight").size(), 25u);
  std::set<std::string> glows;
  for (i32 tick = 0; tick < 8; ++tick) {
    player.step({});
    for (const auto& glow : roomDraws(player, "sprDanceFloorLight")) {
      EXPECT_TRUE(glow.additive);
      glows.insert(glow.texture.string().substr(0, 19));
    }
  }
  EXPECT_EQ(glows.size(), 4u) << "The pulse has four pictures";
  const auto later = roomDraws(player, "sprDanceFloor_");
  EXPECT_NE(later.front().color, tiles.front().color);
  EXPECT_NE(later.front().texture, tiles.front().texture);
}

TEST_F(ClubTest, SpotlightsStayOnTheDanceFloorAndLeaveTheFightAlone) {
  WalkSession player(basement, basement.spawn);
  const auto& lights = basement.danceFloor->spotlights;
  ASSERT_EQ(lights.size(), 4u);
  std::vector<glm::vec2> first;
  f32 longest = 0;
  for (i32 tick = 0; tick < 4'000; ++tick) {
    player.step({});
    const auto& spots = player.state().spotlights;
    if (tick == 0) std::ranges::transform(spots, std::back_inserter(first), &SpotlightState::position);
    for (usize index = 0; index < spots.size(); ++index) {
      const auto& area = lights[index].area;
      const auto position = spots[index].position;
      ASSERT_GT(position.x, area.left) << "after " << tick;
      ASSERT_LT(position.x, area.right) << "after " << tick;
      ASSERT_GT(position.y, area.top) << "after " << tick;
      ASSERT_LT(position.y, area.bottom) << "after " << tick;
      longest = std::max(longest, glm::distance(position, first[index]));
    }
  }
  EXPECT_GT(longest, 60);
  // The rules have their own random numbers.
  WalkRoom plain = basement;
  plain.danceFloor.reset();
  WalkSession dark(plain, plain.spawn);
  for (i32 tick = 0; tick < 4'000; ++tick) dark.step({});
  for (usize index = 0; index < dark.state().enemies.size(); ++index) {
    EXPECT_EQ(dark.state().enemies[index].position, player.state().enemies[index].position);
  }
}

TEST_F(ClubTest, LampsThrowBeamsAndFlash) {
  constexpr glm::vec2 view{480, 270};
  WalkSession player(basement, basement.spawn);
  // Two lamps with four beams each, and four spotlights with a beam and a circle.
  EXPECT_EQ(player.viewBeams(view).size(), 12u);
  EXPECT_EQ(player.viewLights(view).size(), 4u);
  i32 dark = 0;
  for (i32 tick = 0; tick < 519; ++tick) {
    player.step({});
    EXPECT_EQ(player.viewBeams(view).empty(), player.viewLights(view).empty());
    if (player.viewBeams(view).empty()) ++dark;
  }
  EXPECT_EQ(dark, 130) << "They are off in every other step of the flashes";
  EXPECT_TRUE(WalkSession(upstairs, upstairs.spawn).viewBeams(view).empty());
}

}
}
