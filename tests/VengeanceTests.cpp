#include "MissionBot.hpp"

#include "scene/Angles.hpp"
#include "scene/ChapterScreen.hpp"
#include "scene/ClubOwner.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/Home.hpp"
#include "scene/Mask.hpp"

namespace oh::test {
namespace {

// Walks straight from one point to the next one.
void walkAlong(WalkRun& run, std::initializer_list<glm::vec2> points) {
  for (const auto point : points) {
    for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), point) > 4; ++tick) run.step({.movement = point - run.player().position()});
    ASSERT_LE(glm::distance(run.player().position(), point), 4) << point.x << ' ' << point.y;
  }
}

// What the player walks past on his way out of the flat.
constexpr std::initializer_list<glm::vec2> wayOut{{265, 296}, {336, 296}, {336, 230}, {352, 122}, {550, 122}, {550, 60}};

TEST_F(MetroTest, FifteenthMorningLeadsToTheClub) {
  WalkRun run(rooms / "rmSequence14.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  ASSERT_EQ(findArt<HomeArt>(run.room().scenes)->papers.size(), 1u);
  EXPECT_EQ(findArt<HomeArt>(run.room().scenes)->papers.front().note, HomeNote::PoliceFiles);
  EXPECT_FALSE(findScene<HomeScene>(run.player().state().scenes)->home.machineOn);
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  const auto arrows = [&] { return roomDraws(run.player(), "sprArrow_"); };
  ASSERT_EQ(arrows().size(), 1u) << "It points at the files and not at the phone";
  EXPECT_LT(glm::distance(arrows().front().position, glm::vec2(224, 272)), 14);

  // The machine says nothing.
  walkAlong(run, {{472, 384}, {472, 312}, {336, 296}, {265, 296}, {265, 200}, {262, 172}});
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  EXPECT_FALSE(run.player().talking());

  walkAlong(run, {{265, 200}, {240, 264}});
  EXPECT_TRUE(arrows().empty());
  EXPECT_FALSE(run.player().inventory().order);
  run.step({.secondaryPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  finishConversation(run);
  for (i32 tick = 0; tick < 40; ++tick) run.step({.attackPressed = tick % 10 == 0});
  EXPECT_FALSE(run.player().talking()) << "He reads them only once";
  EXPECT_TRUE(arrows().empty());

  walkAlong(run, wayOut);
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FifteenthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::FifteenthHomeHall);
  EXPECT_EQ(run.music(), Music::DeepCover);
  walkAlong(run, {{380, 60}, {380, 210}, {600, 210}});
  EXPECT_TRUE(run.player().carReady());
  const auto& door = run.room().car->doorway;
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) {
    const auto up = (door.top + door.bottom) * 0.5F - run.player().position().y;
    run.step({.movement = std::abs(up) > 4 && run.player().car().phase == CarPhase::Parked ? glm::vec2(0, up) : glm::vec2(1, 0)});
  }
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Vengeance);
  EXPECT_EQ(run.music(), Music::InnerAnimal);
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::MafiaClubEntrance);
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::Vengeance).street);
}

TEST_F(MetroTest, CarOfTheFifteenthMorningWaitsForTheFiles) {
  WalkRun run(rooms / "rmSequence14.room");
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  walkAlong(run, {{472, 384}, {472, 312}, {336, 296}});
  walkAlong(run, wayOut);
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FifteenthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::FifteenthHomeHall);
  EXPECT_FALSE(run.player().carReady());
  // The player goes back up and reads them.
  walkAlong(run, {{380, 60}});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FifteenthHomeHall; ++tick) run.step({.movement = {1, 0}});
  EXPECT_EQ(run.room().id, RoomId::FifteenthHome);
  EXPECT_FALSE(findScene<HomeScene>(run.player().state().scenes)->home.notesRead.any());
}

TEST_F(MetroTest, NightFallsWhenOscarPutsOnHisMask) {
  const auto room = loadWalkRoom(rooms / "rmBossClubFloor1.room");
  EXPECT_FALSE(room.maskSlipCovers[oscarMask].empty());
  // Blue and green are gone everywhere, and all light at the edge.
  const auto dark = [](const WalkSession& player) {
    const auto circle = player.gloom();
    return circle && circle->edgeColor == 0xffffffff && circle->centerColor >> 8 == 0xffffff && (circle->centerColor & 0xff) < 0xff;
  };
  WalkSession player(room, room.spawn);
  EXPECT_FALSE(player.gloom());
  player.chooseMask(UnlockedMasks{}.set(), oscarMask);
  for (i32 tick = 0; tick < 30; ++tick) player.step({});
  EXPECT_FALSE(player.gloom()) << "The menu is bright";
  player.step({.attackPressed = true});
  for (i32 tick = 0; tick < 120 && !player.masked(); ++tick) player.step({});
  ASSERT_TRUE(player.masked());
  EXPECT_FALSE(dark(player)) << "It takes a moment";
  for (i32 tick = 0; tick < 25; ++tick) player.step({});
  EXPECT_TRUE(dark(player));

  // The next floor is dark from the beginning, and nobody wears a mask at home.
  WalkRun run(rooms / "rmBossClubFloor2.room", {.masks = 1U << oscarMask, .mask = oscarMask});
  EXPECT_TRUE(dark(run.player()));
  WalkRun home(rooms / "rmSequence14.room", {.masks = 1U << oscarMask, .mask = oscarMask});
  home.step({});
  EXPECT_FALSE(home.player().gloom());
  // objEffectorHouse rules in the mansion as well.
  for (const auto id : {RoomId::MansionHall, RoomId::MansionBalcony}) {
    const auto mansion = loadWalkRoom(roomPath(rooms, id));
    WalkSession guest(mansion, mansion.spawn);
    guest.wearMask(oscarMask);
    for (i32 tick = 0; tick < 30; ++tick) guest.step({});
    EXPECT_FALSE(guest.gloom());
  }
}

TEST_F(MetroTest, OpenSafeHasThrownItsPapersOnTheFloor) {
  const auto room = loadWalkRoom(rooms / "rmBossClubFloor3.room");
  const auto& draws = room.scenery.draws;
  // The first of two is the shadow.
  const auto find = [&](std::string_view name) { return *std::ranges::find_last(draws, std::filesystem::path(name), &SpriteDraw::texture).begin(); };
  const auto safe = find("sprClubSafe_0");
  const auto papers = find("sprClubSafePapers_0");
  EXPECT_EQ(papers.position, safe.position);
  EXPECT_GT(papers.depth, safe.depth) << "The safe stands on them";
}

// The office of the man who runs the club, on the last floor.
class ClubOwnerTest : public MetroTest {
protected:
  // Puts the player in front of the door to the office. Only the enemies whose number is below this one are alive.
  void enter(PlayerInventory inventory = {}, usize alive = 0, i32 mask = richardMask) {
    run = std::make_unique<WalkRun>(rooms / "rmBossClubFloor3.room", GameProgress{.masks = UnlockedMasks{}.set(), .mask = mask});
    auto state = player().state();
    for (usize index = alive; index < state.enemies.size(); ++index) state.enemies[index].active = false;
    run->setTrial(WalkSession(run->room(), {512, 130}, std::move(state), inventory, 90));
    run->setInvulnerable(true);
  }

  const WalkSession& player() const { return run->player(); }
  const ClubOwnerState& owner() const { return findScene<ClubOwnerScene>(player().state().scenes)->owner; }

  void stepUntil(ClubOwnerPhase phase, const WalkInput& input = {}, i32 limit = 400) {
    for (i32 tick = 0; tick < limit && owner().phase != phase; ++tick) {
      run->step(input);
      heard.insert(heard.end(), run->sounds().begin(), run->sounds().end());
    }
    ASSERT_EQ(owner().phase, phase);
  }

  // Listens to everything until the man begs for his life.
  void listen() {
    stepUntil(ClubOwnerPhase::Notice, {.movement = {0, -1}});
    stepUntil(ClubOwnerPhase::Talk);
    finishConversation(*run);
    stepUntil(ClubOwnerPhase::Plea);
    finishConversation(*run);
    stepUntil(ClubOwnerPhase::Begging);
  }

  glm::vec2 chest() const { return owner().position - 14.0F * directionVector(owner().direction); }

  // Walks around the desk to the man on the floor.
  void grab() {
    const MissionBot bot(*run);
    for (i32 tick = 0; tick < 400 && owner().phase == ClubOwnerPhase::Begging; ++tick) run->step({.movement = bot.toward(chest())});
    ASSERT_EQ(owner().phase, ClubOwnerPhase::Finish);
  }

  bool closed() const {
    return std::ranges::any_of(std::views::iota(usize{0}, player().doors().size()), [&](usize index) { return player().doors()[index].locked(run->room().doors[index]); });
  }
  usize count(Sound sound) const { return static_cast<usize>(std::ranges::count(heard, sound)); }

  std::unique_ptr<WalkRun> run;
  std::vector<Sound> heard;
};

TEST_F(ClubOwnerTest, OfficeOpensOnlyWhenNobodyIsLeft) {
  enter({.weapon = WeaponKind::Knife}, 1);
  for (i32 tick = 0; tick < 60; ++tick) run->step({.movement = {0, -1}});
  EXPECT_TRUE(closed());
  EXPECT_GT(player().position().y, 103);
  EXPECT_EQ(owner().phase, ClubOwnerPhase::Waiting);

  // A man in the arms of the player is not dead.
  auto state = player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  state.enemies.front() = spawnEnemy({EnemyKind::Unarmed, {512, 120}, 0}, state.random);
  state.enemies.front().knockedOut = true;
  state.enemies.front().recovery = 900;
  run->setTrial(WalkSession(run->room(), {512, 124}, std::move(state), {.weapon = WeaponKind::Pistol, .ammo = 13}, 90));
  run->step({.executePressed = true});
  ASSERT_TRUE(player().shielded());
  for (i32 tick = 0; tick < 30; ++tick) run->step({});
  EXPECT_TRUE(closed());
  for (i32 tick = 0; tick < 200 && (player().shielded() || player().remainingEnemies() > 0); ++tick) run->step({.secondaryPressed = tick == 0});
  ASSERT_EQ(player().remainingEnemies(), 0u);
  ASSERT_FALSE(player().shielded());
  for (i32 tick = 0; tick < 5; ++tick) run->step({});
  EXPECT_FALSE(closed());
  EXPECT_TRUE(player().hud().bannerText().empty()) << "The source says nothing here";
  EXPECT_FALSE(player().stairsOpen()) << "One man is left";
  EXPECT_FALSE(player().missionDone());
}

TEST_F(ClubOwnerTest, HoldsThePlayerWhileHeSpeaks) {
  enter({.weapon = WeaponKind::Rifle, .ammo = 12});
  const auto home = owner().position;
  stepUntil(ClubOwnerPhase::Notice, {.movement = {0, -1}});
  const auto place = player().position();
  EXPECT_LT(place.y, 96);
  // Black bars cross the whole view only while somebody talks.
  const auto bars = [&] {
    std::vector<SpriteDraw> draws;
    player().appendHudDraws(draws, {480, 270}, std::nullopt);
    return std::ranges::count_if(draws, [](const SpriteDraw& draw) { return draw.texture == solidTexture && draw.scale.x >= 480; });
  };
  for (i32 tick = 0; tick < 15; ++tick) run->step({});
  EXPECT_EQ(owner().phase, ClubOwnerPhase::Notice);
  EXPECT_EQ(bars(), 0);
  const WalkInput everything{.movement = {1, 1}, .look = glm::vec2(60, 0), .attackHeld = true, .secondaryReleased = true, .executePressed = true};
  stepUntil(ClubOwnerPhase::Talk, everything);
  ASSERT_TRUE(player().talking());
  for (i32 tick = 0; tick < 60; ++tick) run->step({.movement = {1, 1}});
  EXPECT_TRUE(player().talking());
  finishConversation(*run);
  EXPECT_EQ(owner().position, home);
  for (i32 tick = 0; tick < 60; ++tick) run->step(everything);
  EXPECT_EQ(owner().phase, ClubOwnerPhase::Fall);
  EXPECT_EQ(bars(), 0);
  stepUntil(ClubOwnerPhase::Plea, everything);
  EXPECT_TRUE(player().talking());
  EXPECT_NEAR(home.y - owner().position.y, 23.5F, 0.01F) << "He steps back before he falls";
  finishConversation(*run);
  stepUntil(ClubOwnerPhase::Begging);
  EXPECT_LT(glm::distance(player().position(), place), 1);
  EXPECT_EQ(player().inventory().weapon, WeaponKind::Rifle);
  EXPECT_EQ(player().inventory().ammo, 12);
  run->step({.movement = {1, 0}});
  run->step({.movement = {1, 0}});
  EXPECT_GT(player().position().x, place.x) << "The player walks again";
}

TEST_F(ClubOwnerTest, BegsForAsLongAsThePlayerLikes) {
  enter({.weapon = WeaponKind::Rifle, .ammo = 24});
  listen();
  for (i32 tick = 0; tick < 900; ++tick) run->step({.look = cursorOver(player(), owner().position), .attackHeld = tick < 300});
  EXPECT_EQ(player().inventory().ammo, 0) << "Shots go over him";
  EXPECT_EQ(owner().phase, ClubOwnerPhase::Begging);
  EXPECT_GE(owner().frame, 12);
  MissionBot bot(*run);
  bot.go({512, 130});
  EXPECT_FALSE(player().talking()) << "He has said everything";
  EXPECT_FALSE(player().stairsOpen());
  bot.go({512, 80});
  grab();
}

TEST_F(ClubOwnerTest, DiesUnderTwelveBlows) {
  enter({.weapon = WeaponKind::Shotgun, .ammo = 4});
  listen();
  const auto direction = owner().direction;
  const auto score = player().score().summary(0).kills;
  grab();
  EXPECT_TRUE(player().inventory().unarmed());
  EXPECT_EQ(std::ranges::count(player().state().weapons, WeaponKind::Shotgun, &WeaponDrop::kind), 1);
  i32 banners = 0;
  i32 steps = 0;
  for (; steps < 700 && owner().phase == ClubOwnerPhase::Finish; ++steps) {
    EXPECT_TRUE(bodySprite(player()).starts_with("sprClubOwnerDie_"));
    EXPECT_FLOAT_EQ(player().facing(), direction - 180) << "He keeps lying as he fell";
    auto drawn = player();
    drawn.aimAt({0, 60});
    EXPECT_EQ(drawn.facing(), player().facing());
    const bool done = player().missionDone();
    run->step({.movement = {1, 1}, .look = glm::vec2(60, 0), .attackPressed = steps % 5 == 0});
    heard.insert(heard.end(), run->sounds().begin(), run->sounds().end());
    banners += !done && player().missionDone();
  }
  EXPECT_NEAR(steps, 547, 2);
  EXPECT_EQ(banners, 1);
  EXPECT_EQ(count(Sound::Hit), 7u);
  EXPECT_EQ(count(Sound::DoorHit) + count(Sound::Punch), 12u);
  EXPECT_EQ(count(Sound::MissionClear), 1u);
  EXPECT_EQ(std::ranges::count(player().state().effects.stains, EffectSprite::Glasses, &Effect::sprite), 1);
  EXPECT_EQ(player().hud().bannerText(), texts().hud->chapter_clear);
  EXPECT_EQ(run->music(), Music::Static);
  EXPECT_EQ(player().score().summary(0).kills.defeated, score.defeated + 1);
  EXPECT_EQ(player().score().summary(0).kills.points, score.points + 600);
  EXPECT_FALSE(roomDraws(player(), "sprOwnerDead_").empty());
  EXPECT_TRUE(player().stairsOpen());

  // He does not die twice, and the player can walk and fight again.
  for (i32 tick = 0; tick < 200; ++tick) run->step({});
  EXPECT_EQ(owner().phase, ClubOwnerPhase::Dead);
  EXPECT_TRUE(player().hud().bannerText().empty());
  run->step({.look = glm::vec2(60, 0), .attackPressed = true});
  EXPECT_TRUE(player().attacking());
  MissionBot(*run).go({512, 130});
}

// Wherever the player stands at the door, the man falls to a place that he can reach.
TEST_F(ClubOwnerTest, CanBeReachedFromEveryPartOfTheDoor) {
  for (const f32 x : {490.0F, 500.0F, 512.0F, 524.0F, 534.0F}) {
    SCOPED_TRACE(x);
    enter();
    run->setTrial(WalkSession(run->room(), {x, 130}, player().state(), {}, 90));
    listen();
    grab();
    stepUntil(ClubOwnerPhase::Dead, {}, 700);
    MissionBot(*run).go({512, 130});
  }
}

TEST_F(ClubOwnerTest, OscarSeesHimInTheLight) {
  enter({}, 0, oscarMask);
  EXPECT_TRUE(player().gloom());
  stepUntil(ClubOwnerPhase::Notice, {.movement = {0, -1}});
  run->step({});
  EXPECT_FALSE(player().gloom());
  stepUntil(ClubOwnerPhase::Talk);
  finishConversation(*run);
  stepUntil(ClubOwnerPhase::Plea);
  finishConversation(*run);
  stepUntil(ClubOwnerPhase::Begging);
  for (i32 tick = 0; tick < 10; ++tick) run->step({});
  ASSERT_TRUE(player().gloom());
  EXPECT_LT(player().gloom()->edgeColor, 0xffffffff) << "The night falls slowly";
}

TEST_F(ClubOwnerTest, RetryRepeatsTheSceneFromItsStart) {
  for (const auto phase : {ClubOwnerPhase::Notice, ClubOwnerPhase::Talk, ClubOwnerPhase::Plea, ClubOwnerPhase::Begging, ClubOwnerPhase::Finish, ClubOwnerPhase::Dead}) {
    SCOPED_TRACE(static_cast<i32>(phase));
    enter({.weapon = WeaponKind::Rifle, .ammo = 24});
    if (phase < ClubOwnerPhase::Begging) {
      stepUntil(ClubOwnerPhase::Notice, {.movement = {0, -1}});
      stepUntil(phase, {.attackPressed = true}, 900);
    } else {
      listen();
      if (phase > ClubOwnerPhase::Begging) grab();
      stepUntil(phase, {}, 700);
    }
    run->retry();
    EXPECT_EQ(owner().phase, ClubOwnerPhase::Waiting);
    EXPECT_FALSE(player().missionDone());
    EXPECT_FALSE(player().talking());
    EXPECT_EQ(player().inventory().weapon, WeaponKind::Rifle);
    listen();
    grab();
    stepUntil(ClubOwnerPhase::Dead, {}, 700);
    EXPECT_TRUE(player().missionDone());
  }
}

TEST_F(MetroTest, TwoMenInTheClubNeverHaveGuns) {
  const auto arms = [&](std::string_view file, EnemyKind kind) {
    const auto room = loadWalkRoom(rooms / file);
    const auto index = static_cast<usize>(std::ranges::find(room.enemies, kind, &EnemySpawn::kind) - room.enemies.begin());
    i32 guns = 0;
    for (u32 seed = 0; seed < 12; ++seed) {
      auto state = WalkSession(room, room.spawn, {}, {}, 0, {}, seed).state();
      for (auto& enemy : state.enemies) enemy.active = false;
      state.enemies[index].active = true;
      WalkSession player(room, state.enemies[index].position + glm::vec2(12, 34), std::move(state));
      player.setInvulnerable(true);
      const auto& enemy = player.state().enemies[index];
      for (i32 tick = 0; tick < 100 && enemy.kind == kind; ++tick) player.step({});
      EXPECT_NE(enemy.kind, kind);
      guns += isGun(enemy.weapon);
    }
    return guns;
  };
  EXPECT_EQ(arms("rmBossClubFloor1.room", EnemyKind::Sitting), 0);
  EXPECT_EQ(arms("rmBossClubFloor3.room", EnemyKind::Pee), 0);
  EXPECT_GT(arms("rmBossClubFloor1.room", EnemyKind::Smoke), 0) << "The other man has one now and then";
}

TEST_F(MetroTest, DoorOfTheWashroomLeavesABat) {
  const auto room = loadWalkRoom(rooms / "rmBossClubFloor3.room");
  const auto smoker = static_cast<usize>(std::ranges::find(room.enemies, EnemyKind::Smoke, &EnemySpawn::kind) - room.enemies.begin());
  i32 knocked = 0;
  for (u32 seed = 0; seed < 8; ++seed) {
    auto state = WalkSession(room, room.spawn, {}, {}, 0, {}, seed).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.enemies[smoker].active = true;
    WalkSession player(room, {368, 450}, std::move(state));
    player.setInvulnerable(true);
    for (i32 tick = 0; tick < 60 && player.state().weapons.empty(); ++tick) player.step({.movement = {0, -1}});
    if (player.state().weapons.empty() || !player.state().enemies[smoker].knockedOut) continue;
    ++knocked;
    EXPECT_EQ(player.state().weapons.front().kind, WeaponKind::Bat);
  }
  EXPECT_GT(knocked, 0);
}

TEST_F(MetroTest, VengeanceLeadsOverThreeFloorsAndBackToTheCar) {
  EXPECT_EQ(loadWalkRoom(rooms / "rmSequence14Downstairs.room").car->destination.filename(), "rmBossClubFloor1.room");
  const GameProgress before{.totalScore = 100'000, .weapons = 2, .masks = 0b111111111111, .mask = tonyMask};
  WalkRun run(rooms / "rmBossClubFloor1.room", before);
  EXPECT_EQ(run.music(), Music::InnerAnimal);
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::Vengeance).street);
  MissionBot bot(run);
  walkTo(run, {0, 1}, 80);
  bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
  const auto arrows = [&] { return std::pair(roomDraws(run.player(), "sprGoArrow_").size(), roomDraws(run.player(), "sprArrowGray_").size()); };
  using Arrows = std::pair<usize, usize>;
  const auto take = [&](RoomId next) {
    const auto stairs = *std::ranges::find(run.room().stairs, next, [](const auto& stairway) { return roomIdOf(stairway.destination); });
    bot.go(stairs.arrival);
    bot.leave(stairs.direction, next);
  };
  i32 kills = 0;
  for (const auto floor : {RoomId::MafiaClubEntrance, RoomId::MafiaClubFloor2, RoomId::MafiaClubFloor3}) {
    SCOPED_TRACE(roomName(floor));
    ASSERT_EQ(run.room().id, floor);
    kills += static_cast<i32>(run.room().enemies.size());
    bot.clearFloor();
    EXPECT_FALSE(run.player().missionDone());
    const bool last = floor == RoomId::MafiaClubFloor3;
    for (i32 tick = 0; tick < 60 && run.player().hud().bannerText().empty(); ++tick) run.step({});
    EXPECT_EQ(run.player().hud().bannerText(), last ? std::string_view{} : std::string_view(texts().hud->stage_clear));
    if (last) break;
    EXPECT_EQ(arrows(), floor == RoomId::MafiaClubEntrance ? Arrows(1, 0) : Arrows(1, 1));
    take(static_cast<RoomId>(static_cast<i32>(floor) + 1));
  }
  EXPECT_EQ(arrows(), Arrows(0, 0)) << "The stairs are closed until the owner is dead";

  bot.go({512, 130});
  const auto& owner = findScene<ClubOwnerScene>(run.player().state().scenes)->owner;
  for (i32 tick = 0; tick < 1'500 && owner.phase < ClubOwnerPhase::Begging; ++tick) {
    run.step({.movement = owner.phase == ClubOwnerPhase::Waiting ? glm::vec2(0, -1) : glm::vec2(0), .attackPressed = run.player().talking() && tick % 15 == 0});
  }
  ASSERT_EQ(owner.phase, ClubOwnerPhase::Begging);
  for (i32 tick = 0; tick < 1'000 && owner.phase != ClubOwnerPhase::Dead; ++tick) {
    run.step({.movement = bot.toward(owner.position - 14.0F * directionVector(owner.direction))});
  }
  ASSERT_EQ(owner.phase, ClubOwnerPhase::Dead);
  ++kills;
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.music(), Music::Static);
  EXPECT_EQ(arrows(), Arrows(1, 0));

  take(RoomId::MafiaClubFloor2);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  EXPECT_EQ(arrows(), Arrows(1, 1));
  EXPECT_TRUE(run.player().hud().bannerText().empty());
  EXPECT_EQ(run.music(), Music::Static);
  take(RoomId::MafiaClubEntrance);
  EXPECT_EQ(arrows(), Arrows(0, 1)) << "Nothing is left to do upstairs";
  EXPECT_TRUE(run.player().carReady());
  bot.go({208, 70});
  for (i32 tick = 0; tick < 900 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.results()->summary.chapter, Chapter::Vengeance);
  EXPECT_EQ(run.results()->summary.kills.defeated, kills);
  EXPECT_FALSE(run.finished());
  for (i32 tick = 0; tick < 8'000 && run.results(); ++tick) {
    EXPECT_EQ(run.music(), Music::Miami2) << "The music of the shops does not begin here";
    run.step({.attackPressed = tick % 2 == 0});
  }
  ASSERT_TRUE(run.chapterTitle()) << "The last chapter has no morning";
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Showdown);
  EXPECT_EQ(run.music(), Music::TurfMain);
}

// Trauma gives no mask, so the masks after it are not one place behind their chapters any more.
TEST_F(MetroTest, ListOfChaptersShowsTheMaskOfEachChapter) {
  const auto art = loadFrontEndArt(rooms);
  GameProgress progress;
  for (auto& record : progress.chapters) record.cleared = true;
  const auto masks = [&](usize chapter) {
    ChapterScreen screen(progress);
    while (screen.chapter() != chapter) {
      screen.step({});
      screen.step({.direction = {1, 0}});
    }
    screen.step({.confirm = true});
    for (i32 tick = 0; tick < 20; ++tick) screen.step({});
    std::vector<SpriteDraw> draws;
    screen.append(draws, art.chapters, {480, 270}, 1);
    std::vector<std::string> names;
    for (const auto& draw : draws) {
      if (draw.texture.string().starts_with("sprMaskDropFront_")) names.push_back(draw.texture.string());
    }
    return names;
  };
  EXPECT_EQ(masks(static_cast<usize>(Chapter::Deadline)), std::vector<std::string>{"sprMaskDropFront_12"});
  EXPECT_TRUE(masks(static_cast<usize>(Chapter::Trauma)).empty());
  EXPECT_EQ(masks(static_cast<usize>(Chapter::Vengeance)), std::vector<std::string>{"sprMaskDropFront_14"});
  EXPECT_TRUE(masks(static_cast<usize>(Chapter::Vengeance) + 1).empty()) << "The final chapter has none either";
}

TEST(VengeanceRewardTest, GoodResultGivesTheMaskOfOscar) {
  const auto result = [](i32 points) { return MissionResults{.kills = {32, points}, .elapsedSteps = 18'000, .chapter = Chapter::Vengeance}; };
  EXPECT_FALSE(ResultsScreen(result(20'000), {.masks = 1}).newMask());
  ResultsScreen screen(result(74'000), {.masks = 1});
  ASSERT_TRUE(screen.newMask());
  while (screen.page() != ResultsPage::Mask) {
    for (i32 tick = 0; tick < 600 && !screen.canContinue(); ++tick) screen.step(true, false);
    screen.nextPage();
  }
  screen.step(false, true);
  EXPECT_TRUE(screen.progress().masks.test(oscarMask));
  EXPECT_TRUE(screen.progress().record(Chapter::Vengeance).cleared);
}

}
}
