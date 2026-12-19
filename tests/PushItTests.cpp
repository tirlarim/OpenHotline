#include "MissionBot.hpp"

#include "scene/Angles.hpp"

namespace openhotline::test {
namespace {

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

}
}
