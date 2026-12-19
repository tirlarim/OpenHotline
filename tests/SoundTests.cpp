#include "TestSupport.hpp"
#include "gmx/SoundSources.hpp"

namespace openhotline::test {
namespace {

using Sounds = std::vector<Sound>;

Sounds sorted(Sounds sounds) {
  std::ranges::sort(sounds);
  return sounds;
}

// Steps with one input until something is heard.
Sounds firstSounds(WalkSession& player, const WalkInput& input, i32 limit) {
  for (i32 tick = 0; tick < limit; ++tick) {
    player.step(input);
    if (!player.state().sounds.empty()) return player.state().sounds;
  }
  return {};
}

TEST_F(MetroTest, EverySoundHasARecording) {
  const auto sources = loadGmxSounds(rooms);
  for (i32 sound = 0; sound < static_cast<i32>(Sound::Count); ++sound) {
    EXPECT_TRUE(std::ranges::contains(sources, static_cast<Sound>(sound), &SoundSource::sound)) << sound;
  }
  for (const auto& source : sources) {
    EXPECT_TRUE(std::filesystem::is_regular_file(source.file)) << source.file;
    EXPECT_GT(source.volume, 0);
    EXPECT_LE(source.volume, 1);
  }
}

TEST_F(MetroTest, StrikesSoundLikeTheirWeapon) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  const WalkInput strike{.look = glm::vec2(60, 0), .attackPressed = true};
  const auto heard = [&](WeaponKind weapon) {
    auto player = makeCombatTrial(room, CombatTrial::Strike, weapon);
    player.step(strike);
    return sorted(player.state().sounds);
  };
  EXPECT_EQ(heard(WeaponKind::None), sorted({Sound::Swing, Sound::DoorHit}));
  EXPECT_EQ(heard(WeaponKind::Bat), sorted({Sound::Swing, Sound::Hit, Sound::Punch}));
  EXPECT_EQ(heard(WeaponKind::Knife), sorted({Sound::Swing, Sound::Cut}));

  auto miss = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  miss.step({.look = glm::vec2(-60, 0), .attackPressed = true});
  EXPECT_EQ(miss.state().sounds, Sounds{Sound::Swing});
  miss.step({});
  EXPECT_TRUE(miss.state().sounds.empty()) << "A sound must be reported in one step only";
}

TEST_F(MetroTest, ExecutionsSoundOnEveryBlow) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  const auto blows = [&](WeaponKind weapon, Sound sound) {
    auto player = makeCombatTrial(room, CombatTrial::Execution, weapon);
    player.step({.executePressed = true});
    i32 count = 0;
    for (i32 tick = 0; tick < 300 && player.executing(); ++tick) {
      player.step({.attackPressed = true});
      count += static_cast<i32>(std::ranges::count(player.state().sounds, sound));
    }
    EXPECT_FALSE(player.executing());
    return count;
  };
  EXPECT_EQ(blows(WeaponKind::Bat, Sound::Hit), 3);
  EXPECT_EQ(blows(WeaponKind::Knife, Sound::Cut), 1);
  EXPECT_GE(blows(WeaponKind::None, Sound::WeaponHit), 2);
  EXPECT_EQ(blows(WeaponKind::None, Sound::Punch), 1) << "Only the last punch breaks the skull";
}

TEST_F(MetroTest, WeaponsAndDoorsAreHeard) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto pickup = makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Pipe);
  pickup.step({.look = glm::vec2(60, 0), .secondaryReleased = true});
  EXPECT_EQ(pickup.state().sounds, Sounds{Sound::PickUp});
  pickup.step({.look = glm::vec2(60, 0), .secondaryReleased = true});
  EXPECT_EQ(pickup.state().sounds, Sounds{Sound::Throw});
  EXPECT_EQ(firstSounds(pickup, {}, 200), Sounds{Sound::WallHit});

  for (usize index = 0; index < room.doors.size(); ++index) {
    if (room.doors[index].solid) continue;
    SCOPED_TRACE(index);
    auto slam = makeDoorTrial(room, index, DoorTrial::PlayerSlam);
    const WalkInput push{.movement = room.doors[index].horizontal ? glm::vec2(0, -1) : glm::vec2(1, 0)};
    EXPECT_EQ(firstSounds(slam, push, 20), Sounds{Sound::DoorOpen});
    EXPECT_EQ(firstSounds(slam, push, 20), Sounds{Sound::DoorHit});
  }
}

TEST_F(MetroTest, EnemyAttackAndDeathAreHeard) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto attack = makeAiTrial(room, AiTrial::MeleeAttack);
  Sounds heard;
  for (i32 tick = 0; tick < 200 && !attack.dead(); ++tick) {
    attack.step({});
    heard.insert(heard.end(), attack.state().sounds.begin(), attack.state().sounds.end());
  }
  ASSERT_TRUE(attack.dead());
  EXPECT_EQ(std::ranges::count(heard, Sound::Swing), 1);
  EXPECT_EQ(std::ranges::count(heard, Sound::Hit), 1);
}

TEST_F(MetroTest, TrainAndCarAreHeardOnce) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  startTrial(run, RunTrial::Train);
  run.setInvulnerable(true);
  i32 doors = 0;
  for (i32 tick = 0; tick < 260; ++tick) {
    run.step({});
    doors += static_cast<i32>(std::ranges::count(run.sounds(), Sound::SubwayDoor));
  }
  EXPECT_EQ(doors, 1);

  WalkRun departure(rooms / "rmAlley.room.gmx");
  startTrial(departure, RunTrial::AlleyDeparture);
  Sounds car;
  bool results = false;
  for (i32 tick = 0; tick < 400 && !results; ++tick) {
    results = departure.step({.movement = {0, -1}});
    car.insert(car.end(), departure.sounds().begin(), departure.sounds().end());
  }
  ASSERT_TRUE(results);
  EXPECT_EQ(car, (Sounds{Sound::CarOpen, Sound::CarClose, Sound::CarEngine}));
  departure.step({});
  EXPECT_TRUE(departure.sounds().empty()) << "The results screen must not repeat the last sounds";
}

TEST_F(MetroTest, TrainPassesAfterTheBriefcaseIsTaken) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  ASSERT_TRUE(startTrial(run, RunTrial::Briefcase));
  run.step({.attackPressed = true});
  for (i32 tick = 0; tick < 24; ++tick) run.step({});
  for (i32 tick = 0; tick < 18; ++tick) {
    const auto delta = run.player().state().briefcase->position - run.player().position();
    if (glm::length(delta) <= 6) break;
    run.step({.movement = glm::normalize(delta)});
  }
  run.step({.secondaryPressed = true, .secondaryReleased = true});
  ASSERT_TRUE(run.player().inventory().briefcase);
  i32 heardAt = 0;
  f32 strongest = 0;
  for (i32 tick = 1; tick <= 400; ++tick) {
    run.step({});
    if (std::ranges::contains(run.sounds(), Sound::Train)) heardAt = tick;
    strongest = std::max(strongest, run.player().state().effects.shake);
  }
  EXPECT_EQ(heardAt, 40);
  EXPECT_NEAR(strongest, 4.5F, 0.01F);
  EXPECT_EQ(run.player().state().effects.shake, 0);
}

}
}
