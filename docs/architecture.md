# Architecture of OpenHotline

This document explains how the code is put together and why, and how to add a scene. [Building](building.md) explains how to build, [How the game plays](gameplay.md) what each screen does, and the project map in [Development](development.md#project-map) says what each file is for. The [review](architecture-review.md) and the [tasks](architecture-tasks.md) tell how the code came to this state.

- [Layers](#layers)
- [From a key to a picture](#from-a-key-to-a-picture)
- [Where things are kept](#where-things-are-kept)
- [The simulation step](#the-simulation-step)
- [Scenes](#scenes)
- [How to add a scene](#how-to-add-a-scene)
- [Checkpoints and frames between two steps](#checkpoints-and-frames-between-two-steps)
- [From the room to the screen](#from-the-room-to-the-screen)
- [How the tests play the game](#how-the-tests-play-the-game)
- [What the code does not do](#what-the-code-does-not-do)

## Layers

| Directory | Contents | Includes |
| --- | --- | --- |
| `src/errors/` | The one type of exception, `RuntimeError` | nothing of the project |
| `src/scene/` | The game: rules, state, menus, and what to draw as a list of sprites | `errors` |
| `src/gmx/` | Loads the rooms, the pictures and the words that the build has baked | `scene`, `errors` |
| `src/render/` | Metal: turns lists of sprites into a picture | `scene`, `gmx`, `errors` |
| `src/audio/` | Sounds and music | `scene`, `gmx`, `errors` |
| `src/storage/` | The saved profile: JSON files for the settings and the progress. Knows SDL, but nothing of Apple | `scene`, `gmx`, `errors` |
| `src/inspector/` | The inspector of Dear ImGui and its trials | `scene`, `gmx`, `errors` |
| `src/app/` | The game in its window: the host of `GameLoop`, the interface of the window, and the controls of the touch screen | all but `macos` and `ios` |
| `src/macos/` | The window, the cursor, the refreshes of the display, the About window, the bug report and the updates on macOS | `app`, `scene`, `storage`, `errors` |
| `src/ios/` | The window, the fingers and the refreshes of the display on iPadOS | `app`, `scene`, `storage`, `errors` |

Keep these rules:

- `src/scene` never includes `src/gmx`, `src/render`, `src/audio`, `src/storage`, `src/inspector`, `src/app`, `src/macos` or `src/ios`, and no header of SDL, Metal or AppKit. So the whole game runs in a test without a window and without a GPU.
- `src/scene` still needs rooms. It declares the functions that load them, such as `loadRoom` in `Room.hpp` and `loadResultsArt` in `Results.hpp`, and `src/gmx` defines them. The declaration names only types of `src/scene`.
- Names of GameMaker objects and sprites (`objPhone`, `sprArrow`) are for `src/gmx`. The rules see an `EnemyKind`, an `EnemySprite` or a list of frames. The original names appear in comments of `src/scene` where a rule copies an event of the original.
- The words of the game are in `resources/text/`, and the code reads them through `texts()`.

## From a key to a picture

```
SDL events ─► GameLoop ─► GameRun ─► RoomSession        60 steps per second
                                        │
display    ─► GameLoop::frame ─► GameRun::view ─► RoomRenderer   once per frame
```

| Class | Responsible for |
| --- | --- |
| `GameLoop` | The main menu, the pause and the game. Turns time into steps of 1/60 s and collects the presses in between. Asks the system only through the interface `GameHost` |
| `GameRun` | The way through the story: loads rooms, keeps the floors that the player has left, checkpoints, retries, fades, and the full-screen scenes (results, titles, drives, credits) |
| `RoomSession` | The player in one room: the simulation step, and everything that can be drawn there |
| `RoomRenderer`, `SceneRenderer` | The picture of a room, and the picture of a full-screen scene |

A full-screen scene has nothing to do with the scenes below. `GameRun` keeps the active one in the variant `screen_`, so there is never more than one. The type `GmxScene` is a finished list of sprites with a camera.

## Where things are kept

| Type | Contents | Lifetime |
| --- | --- | --- |
| `Room` | The room as it was loaded: obstacles, doors, places of the enemies, pictures. Nobody changes it | Until the player leaves |
| `RoomState` | What has changed in it: enemies, weapons, bullets, doors, effects, scenes, the random numbers, the sounds of this step | Copied with every checkpoint. `GameRun` keeps the one of every floor |
| `Player`, `PlayerView` | The player, and his camera with the crosshair | The session |
| `Talk`, `DateTitle`, `Hud`, `MissionScore` | Who speaks, the date on a black screen, the interface, the points | The session |

**The state is a value.** Everything that can change is data that a plain copy copies: vectors, numbers, optionals. Nothing in it points to something else that changes. The checkpoints, the retry, the frame between two steps and many tests are nothing but copies of a `RoomSession`. A pointer to a part of the state would show the wrong copy afterwards.

**Rules are functions, not methods.** They get what they need as arguments:

- The player: `walk`, `fight`, `die` and others take the `Player` and a `PlayerWorld` or a `Ground`.
- The enemies: `EnemyState` is the same struct for all, and `EnemyKind` picks the behavior. The rules take an `EnemyEnvironment`.

**Rooms have an identity.** `RoomId` names a room, and the table in `Rooms.hpp` says of each one its file, title, chapter, kind and music. A rule asks a question such as `inHospital(room)` or `peaceful(room)`, and never compares a file name.

## The simulation step

`RoomSession::step` moves a room by 1/60 s. A rule counts steps and never looks at the time of a frame. The order is part of the game, because it decides for example who shoots first. `stepWorld` in `RoomSession.cpp` is this list. The names in capitals are the moments when the scenes of the room have their turn (`SceneStage`).

1. The sounds of the last step go away. Blood, smoke and the noise on the screen move on.
2. Bullets fly and hit. Boiling water and doors move. **Opening**
3. If the car drives away, it moves, then **Finale**, and the step ends here.
4. The briefcase. **Surroundings** The exits of the house close behind the player.
5. Elevators, knives of the biker, banners. **Fixtures**
6. If the player is dead: his body slides, the dogs come, the enemies move, **Finale**, **Opponents**, and the step ends here.
7. The choice of a mask, the helmet. Somebody's words go on, the lights of a story change. **Talks** (not after the story of the room is over)
8. The session asks what is left to the player (`sceneHold`) and takes the rest out of his input. From here on this is the input of the step.
9. The locked aim. **Walk** The player walks, pushes doors and turns.
10. If he has the full control and the room is not `peaceful`: **Press**, then **Use** if he does not kill somebody right now, then his weapon.
11. The enemies move and strike. **Opponents** If a blow has hit him, he dies and the step ends here.
12. **Finale**
13. **Camera**, or the view follows the player. Then the car, if he gets in.
14. The points, the combos, the signs, and whether the stage or the mission is done.

Two generators give the random numbers. `RoomState::random` is for the rules and `EffectState::random` for what is only seen. Both belong to the state, so the same input in a copy gives the same game. Never use another one in a room. A test and a trial always begin with the same seed, and a real game gets a new one for every room.

## Scenes

A scene is something that a few rooms have and all others do not: the van, the telephone, the hospital. A room has from none to about five of them. Each lies in files of its own, and no code of the session, the renderer or the loader of rooms knows its name.

It has three parts:

| Part | Base class | Contents |
| --- | --- | --- |
| The art | `SceneArt` in `src/scene/Scene.hpp` | Pictures and places. Loaded once with the room, never changes |
| The scene | `Scene` in the same file | The state and the rules |
| The loader | `SceneArtLoader` in `src/gmx/SceneArtLoader.hpp` | Takes the objects of the scene out of the room and makes the art |

`Room::scenes` has the art and `RoomState::scenes` the scenes, in the same order. `SceneArt::start` makes the scene when the room begins.

### The questions

A scene answers only the questions that concern it. All have a default that does nothing.

| Function | When | What to do |
| --- | --- | --- |
| `step(stage, world)` | At every stage of the step | Change the state. Return `Turn::Taken` to take the rest, see below |
| `hold(hold, facts)` | Several times in a step and a frame | Say what the player cannot do now, where the camera goes, and what the picture hides |
| `report(progress, state)` | Any time, also after the player has left the room | Say how far he has come: the mission is done, the car is ready, the stairs are shut |
| `reshape(shape)` | When the walls are built | Add and remove obstacles. Call `world.room.updateGeometry(world.state)` after a change |
| `draw(draws, facts)` | Every frame | Append sprites to the room |
| `drawOver(draws, facts, viewSize)` | Every frame | Append sprites over the room, from the top-left corner of the view |
| `playerPose(facts)` | Every frame | Give the player another picture. `PlayerPose.hpp` has helpers such as `play` |
| `blend(previous, amount)` | Every frame | Move the positions back towards the last step |
| `targets()` | Every step | The places that the player can lock his aim on |
| `stopBullet`, `stopKnife` | For each bullet of the player and each knife of the biker | Return true if it stops here |
| `music(state)`, `musicVolume()` | Every frame | Another track, and how loud it is |

### The stages

| Stage | Input | Dead player | `Taken` means | Good for |
| --- | --- | --- | --- | --- |
| `Opening` | as pressed | yes | The step ends | Taking over the whole step |
| `Surroundings` | as pressed | yes | The step ends | Something large that moves through the room |
| `Fixtures` | as pressed | yes | The step ends | Things that go on whatever the player does |
| `Talks` | as pressed | no | nothing | People who speak, and everything in peaceful rooms |
| `Walk` | left to him | no | nothing | Making the player walk: set `world.script` |
| `Press` | left to him | no | He does not fight | A click on something |
| `Use` | left to him | no | He does not strike | The same, but not while he kills somebody, and never for the biker |
| `Opponents` | as pressed | yes | nothing | Somebody who fights: set `world.blow` to hit the player |
| `Camera` | left to him | no | The view stays where the scene has put it | Moving the view |
| `Finale` | as pressed, but empty if he is dead or somebody speaks | yes | nothing | What has to see the end of the step |
| `Retry` | none | yes | He does not go back to the checkpoint | The story goes on after a death |
| `Arrival` | none | no | nothing | The player comes in from another floor |

If one scene takes a stage, the scenes after it do not get this stage in this step.

Five things are easy to miss:

- In a room where `peaceful` is true (homes, shops, dreams, the hospital) there is no `Press` and no `Use`. Look at the press in `Talks`.
- A player without the full control has no `Press` and no `Use` either. A scene that holds him has to look at the press in another stage.
- "As pressed" is the input before the session has taken anything out of it. Somebody may be speaking. The click that ends his words also arrives at this stage. `world.talk.conversation` still has a value in that step, and `world.talk.talking()` is already false, so test `conversation`.
- A press lasts one step. `input.acts()` is true for either mouse button and for Space.
- A scene that only reads gets `SceneFacts`, and one that may change things gets `SceneWorld`. `world.facts()` and `world.players()` turn the second one into what the other functions need.

### What a scene holds and reports

`SceneHold` (in `SceneHold.hpp`) has three parts: `player`, `camera` and `picture`. All scenes write into the same one, then the menu of the masks, the date, the story, the biker and the car. So write with the functions that let the strictest answer win:

```cpp
hold.player.limitTo(PlayerControl::Look);   // he only looks around
hold.camera.limitTo(CameraMode::Centered);  // the view rests at him
hold.picture.hidesCrosshair = true;
```

Do not keep the answer. It can change within a step, so the session asks again each time.

`Progress` (in `Scene.hpp`) has the questions about the mission. All scenes of the room write into the same one too, but here the last scene in the list wins, so write only what you mean. An empty `std::optional` leaves the answer to the rules of the room.

## How to add a scene

The example is a small scene that the game does not have: the player can turn the jukebox of the bar off and on again. It compiles as it stands here.

### 1. The art and the state: `src/scene/Jukebox.hpp`

```cpp
#pragma once
#include "Collision.hpp"
#include "GmxScene.hpp"
#include "Scene.hpp"
#include <types/types.h>
#include <memory>
#include <utility>
#include <vector>

namespace oh {

// The jukebox of the bar. The player can turn it off.
struct JukeboxArt final : SceneArt {
  CollisionBox bounds;
  SpriteDraw arrow;

  xyz::polymorphic<Scene> start(RoomState& state) const override;
};

class JukeboxScene final : public Scene {
public:
  explicit JukeboxScene(std::shared_ptr<const JukeboxArt> pictures) : art_(std::move(pictures)) {}

  bool off = false;
  f32 volume = 1;

  Turn step(SceneStage stage, const SceneWorld& world) override;
  void draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const override;
  f32 musicVolume() const override { return volume; }

private:
  bool near(const Player& player, const Room& room) const;

  std::shared_ptr<const JukeboxArt> art_;
};

}
```

- Everything that changes is a plain value in the scene. The art is behind a `shared_ptr<const ...>`, because the state of a floor can outlive its `Room`.
- The state is public, so a test can look at it.

### 2. The rules: `src/scene/Jukebox.cpp`

```cpp
#include "Jukebox.hpp"
#include "Palette.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include <algorithm>

namespace oh {

xyz::polymorphic<Scene> JukeboxArt::start(RoomState&) const { return makeScene<JukeboxScene>(*this); }

bool JukeboxScene::near(const Player& player, const Room& room) const { return overlaps(reach(player, room), art_->bounds); }

Turn JukeboxScene::step(SceneStage stage, const SceneWorld& world) {
  // Nobody fights in the bar, so there is no SceneStage::Press.
  if (stage != SceneStage::Talks) return Turn::Open;
  if (world.input.acts() && !world.talk.conversation && near(world.player, world.room)) {
    off = !off;
    world.state.sounds.push_back(Sound::PickUp);
  }
  constexpr f32 fade = 0.05F;
  volume = std::clamp(volume + (off ? -fade : fade), 0.0F, 1.0F);
  return Turn::Open;
}

void JukeboxScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  if (!near(facts.player, facts.room)) return;
  auto arrow = art_->arrow;
  arrow.position.y += 3 * gm::cosine(static_cast<f32>(facts.state.effects.ticks) * 8);
  draws.push_back(std::move(arrow));
}

}
```

The left button is `input.attackPressed`, the right one `secondaryPressed`, and Space `executePressed`. Does something touch the player? `overlaps(collisionShape(world.room.playerMask, world.player.position), box)`.

To hit him, set `world.blow` to an `EnemyHit` with the weapon and the place of the attacker, but only if it is still empty: the first blow of a step counts. To remember a checkpoint, set `world.state.checkpoint = true` for one step. Do it in `Finale` and only if the player lives, because at an earlier stage he can still die in the same step.

Useful headers: `Angles.hpp` (a direction as a vector and back), `Collision.hpp`, `Enemy.hpp` (`EnemyHit`), `PlayerMovement.hpp` (where the player can stand and what he reaches), `PlayerCombat.hpp` (his weapon and his hands), `Mission.hpp` (`remainingEnemies`), `Effects.hpp` (blood, smoke, the shaking camera), `SpriteDraws.hpp` (a figure with its shadow), `Texts.hpp` (words). To speak, call `world.talk.say(world.player, {texts().speeches->dog_owner, Face::DogOwner})`.

### 3. The loader: `src/gmx/JukeboxLoader.hpp` and `.cpp`

```cpp
#pragma once
#include "SceneArtLoader.hpp"

namespace oh {
struct JukeboxArt;
}

namespace oh::gmx {

class JukeboxLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  std::shared_ptr<JukeboxArt> jukebox_;
};

}
```

```cpp
#include "JukeboxLoader.hpp"
#include "scene/Jukebox.hpp"
#include <utility>

namespace oh::gmx {

bool JukeboxLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objJukebox") return false;
  jukebox_ = std::make_shared<JukeboxArt>();
  jukebox_->bounds = draft.maskBounds(instance);
  jukebox_->arrow = draft.resources.animation("sprArrow", draft.resources.object("objEffectorHouse").depth).front();
  jukebox_->arrow.position = instance.draw.position;
  // The furniture and its lights stay in the room.
  return false;
}

std::shared_ptr<const SceneArt> JukeboxLoader::finish(const RoomDraft&) { return std::move(jukebox_); }

}
```

- `place` sees every object of the room once. `true` means that the object belongs to the scene alone, so nobody else draws it or makes it solid. With `false` it goes on to the other loaders.
- Many objects are in several rooms. To limit the scene to one of them, look at `draft.room.id` as well.
- `instance.draw` has the place, the angle, the color and the depth of the object, but no picture yet. `draft.placed(instance, instance.sprite, instance.draw.depth)` gives the frames of its own picture at its place. `instance.shadow` is where its shadow lies, if it has one.
- If the scene takes a solid object, it must add it to `draft.room.obstacles` itself. If shots and glances pass over it, as over a table, it also goes into `lowObstacles`.
- If an obstacle goes later, add it to the room all the same and name it in `RoomShape::opened` from that moment. `opened` finds an obstacle only if the box is exactly equal. An obstacle that comes later is only in `RoomShape::closed`. The session also asks for `reshape` when the room begins.
- `finish` returns an empty pointer in every room without this scene. Moving the pointer out does that.
- Take pictures from `draft.resources.animation`. It also gives their depth a layer in the renderer. For a picture that comes from somewhere else, call `draft.resources.addDepth`.

### 4. The list: `src/gmx/SceneArtLoader.cpp`

Include the header and add one line to `sceneArtLoaders()`:

```cpp
loaders.push_back(std::make_unique<JukeboxLoader>());
```

The order in this list is the order of the turns in a step. It matters only between scenes of the same room. Nothing else in the code changes, and CMake finds the new files by itself.

### 5. The room and the words

The object has to be in a room. The rooms are JSON files in [`resources/rooms/`](../resources/rooms/README.md), and `objects.json` and `sprites.json` describe the objects and the sprites. New words go into [`resources/text.fbs`](../resources/text.fbs) and into the file of every language.

### 6. The test

```cpp
#include "TestSupport.hpp"
#include "scene/Jukebox.hpp"

namespace oh::test {
namespace {

TEST_F(GameTest, JukeboxCanBeTurnedOff) {
  const auto room = loadRoom(rooms / "rmBar1.room");
  const auto art = findArt<JukeboxArt>(room.scenes);
  ASSERT_TRUE(art);
  const auto& bounds = art->bounds;
  // He stands below it and looks up.
  RoomSession player(room, {(bounds.left + bounds.right) / 2, bounds.bottom + 12}, std::nullopt, {}, 90);
  player.step({.executePressed = true});
  EXPECT_TRUE(findScene<JukeboxScene>(player.state().scenes)->off);
  for (i32 tick = 0; tick < 30; ++tick) player.step({});
  EXPECT_EQ(player.musicVolume(), 0);
  player.step({.executePressed = true});
  EXPECT_FALSE(findScene<JukeboxScene>(player.state().scenes)->off);
}

}
}
```

`TestSupport.hpp` has helpers such as `roomDraws` (what the room draws from some sprites) and `movementSession` (a room where no enemy moves). `RoomSession::reachedCheckpoint` tells whether the last step asked for a checkpoint.

`findScene` and `findArt` are for tests, trials and the inspector. The rules of the game never ask for a scene by its type.

Then add the files to the project map in the README.

### Before you finish

- Does the scene look right in the middle of a fade, after a retry, and after the player has left the floor and come back?
- Does everything that moves have a line in `blend`? Otherwise it jerks at 120 Hz. `blend` gets the same scene as it was one step before. Only things that come and go in a list need a `previous` place of their own, because their index changes.
- If the player has nothing to aim at, is the crosshair hidden?
- Can the player die at every moment of it?
- Did all scenes of other rooms stay as they were? `./scripts/compare_simulation.py` tells.

## Checkpoints and frames between two steps

**A checkpoint** is the copy `retry_` in `GameRun`. It is made when a room begins, and when a scene sets `world.state.checkpoint = true`, at the moment of a fight from which the player should begin again. A retry copies it back. `Progress::sendsBack` does the same without a death, as in the hospital.

**A floor that the player leaves** stays as a `RoomState` in `GameRun::savedRooms_`. The next session of this room continues with it, and the scenes get the stage `Arrival`. A car leaves all floors behind.

**A frame** rarely falls on a step. `GameRun::view` makes a third copy between the last two steps with `RoomSession::between` and turns the player to the newest place of the mouse. So the picture follows a fast display while the rules stay at 60 Hz. Only positions and angles blend. The frames of animations change with the steps, as in the original. A jump must not slide: use `blendPosition` and `blendDirection` from `Blend.hpp`. After a cut, such as a new room, there is no last step, so nothing blends.

Drawing never changes the simulation. All functions that draw are `const`, and `view` returns a copy.

## From the room to the screen

`RoomSession` gives the renderer lists of `SpriteDraw`: the name of an image, a place, an angle, a color and a depth. A greater depth lies further down, as in GameMaker.

The scenery of a room never changes, so the renderer draws it only once, when the room loads. But people walk between its parts: over the floor and under a lamp. So `RoomRenderer` cuts the scenery into layers at every depth in `Room::depths` and sorts the moving sprites in between. `Room::depths` fills itself while the pictures load.

Over the room lie the darkness of a room with lights, the interface, the fade, and the dark edge of the picture. A dizzy player needs the room in a picture of its own first, which is what `RoomRenderer::prepare` is for.

Every buffer that the CPU writes has one part for each of the `maxFramesInFlight` frames, so a frame never overwrites what the GPU still reads.

## How the tests play the game

Most tests press keys and look at what happens, through the same functions as the app:

| Entry | For |
| --- | --- |
| `RoomSession(room, place)` and `step(input)` | One rule in one room |
| `GameRun(path)` and `step(input)` | Whole missions with stairs, retries and results |
| `GameLoop` with a `FakeHost` | Menus, pause, time and sound, without a system |
| `RoomRenderer`, `SceneRenderer` | Pixels, in `RenderTests.mm`, on the real GPU without a window |

- `GameTest` in `tests/TestSupport.hpp` is the fixture. It has the path of the rooms and loads the words.
- `MissionBot` finds its way through a building and kills everybody. `MansionBot` does the last fights.
- `GameRun::setTrial` puts a prepared session into a run. `Trials.cpp` has set-ups that the inspector uses too.
- `LayerTests.cpp` watches every step of all these tests and fails if something is drawn at a depth without a layer.

**After a change that must not change the game**, run `./scripts/compare_simulation.py`. It builds the last commit beside the working tree, plays all tests in both, in four ways, and names the first step that differs. `--profile` then loads and draws every room once.

## What the code does not do

- **No entity component system.** It helps when many entities are built from repeating parts. Here a room has some tens of entities, and the difficulty is in one-off scenes and in the order of the rules. An ECS would hide that order, and the state would be harder to copy.
- **No class hierarchy of enemies.** An enemy changes his role during the game. After a knockout he has no weapon, and when he takes one he behaves in another way. An object cannot change its class, so `EnemyState` is one flat struct. Scenes do have a base class, because a scene stays what it is.
- **No optimization of the step.** On an Apple M3 Max the step and the encoding of a frame take less than 0.1 ms together in most rooms, and a frame at 60 Hz has 16.67 ms. That is why a copy of the whole session in every step and every frame is the simple and right solution. Measure with `--profile` before you change it.
