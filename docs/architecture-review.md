# Architecture review of OpenHotline

> This review describes a past state. All of its tasks are done since 20 December 2026, so the classes, the files and the numbers below are not those of today. What is still true has moved to [the architecture](architecture.md).

This document joins two independent reviews of the code. Both describe commit `a021987` of 20 December 2026, and neither changed the code. The task about the table of rooms was done after them, in commit `0b48df8`.

## Goal

The project must be fit to serve as an example: it can be published and shown as a model of how to write such a game. So the question is not whether a refactoring pays off for a finished game. The question is whether the code becomes correct and clear. The amount of work is not an argument against a change. Two arguments are: the risk to break a finished game, and a technique that does not fit this game.

## Verdict

The top level is already exemplary: the layers, the fixed step, the state that can be copied, the tests. One large knot looks bad: the class `WalkSession` with 313 methods, and everything that follows from it. It must be taken apart completely, not patched.

The work has two stages. The first one has fixes and preparation that are safe on their own. The second one is the main rebuild: the player as a separate entity, and the scripted scenes as independent modules. ECS and a class hierarchy of enemies are not necessary for this goal either: they would make the example worse.

## What to keep

- **The layers.** `src/scene` has the rules of the game, `src/render` has Metal, `src/gmx` loads the resources, `src/audio` has the sound, and `src/macos` connects the game to the system. `src/scene` includes neither the renderer nor SDL nor Metal.
- **The fixed step of 60 Hz and the interpolation between steps.**
- **The flat state that can be copied.** `WalkRoomState` keeps separate arrays of enemies, doors, weapons, bullets and effects. So a checkpoint, a retry and a frame between two steps are each a copy of `WalkSession`.
- **The tests.** 539 GoogleTest cases in 14 thousand lines. They play through the public API (`WalkRun::step` with input), so a rebuild of the internals does not break them. They are the main safety net of all this work.
- **`EnemyEnvironment`** in `src/scene/EnemyRules.hpp`, as the way to pass dependencies to the rules of the enemies.

## Numbers

| Metric | Value |
|---|---:|
| Lines of code in `src/`, without comments and empty lines | 27,461 |
| Lines of code in the tests | 14,134 |
| Game rooms | 107 |
| Methods of `WalkSession` | 313 |
| Files that implement them | 34 |
| Commits that changed `WalkSession.cpp` | 103 of 336 |

The most complex functions, measured with Lizard at commit `a021987`:

| Function | Lines | Cyclomatic complexity |
|---|---:|---:|
| `WalkSession::stepWorld` | 193 | 169 |
| `runWalkApp` | 292 | 135 |
| `createLook` | 147 | 110 |
| `WalkSession::appendPlayerDraws` | 223 | 95 |
| `stepEnemies` | 136 | 78 |
| `playerMelee` | 135 | 76 |
| `WalkSession::stepExecution` | 126 | 74 |
| `WalkRun::advance` | 149 | 69 |
| `stepBullets` | 138 | 69 |

The list also had `WalkRun::music` (149) and `chapterOf` (116). Commit `0b48df8` replaced them with the table of rooms.

## Bugs

Both are fixed in task 1. The text below describes commit `a021987`. Both came from the same cause: several places kept the state of the game and the state of the renderer in step by hand.

### A restart from the pause menu during the title of a chapter

The game crashed. The bug was found in the code and confirmed in the running game: a restart crashed the game during the title of a chapter, the title of a part and the rewind.

1. The player opens the pause menu during the title of a chapter and selects the restart. The pause is available in all scenes except the credits and the last ride.
2. `WalkRun::restartMission` calls `startChapter` when a title is active, so the title starts again.
3. Line 870 of `src/macos/MacApp.mm` then calls `renderer.showWalkRoom(room)` without a condition.
4. `MetalView::showWalkRoom` destroys `sceneRenderer_`.
5. The next frame draws the title, and `MetalView::encodeContent` uses the empty `sceneRenderer_`.

The same applies to the two other branches of `restartMission`: the title of a part and the rewind. The test `RestartDuringTheTitleShowsItAgain` in `tests/PauseTests.cpp` checks only the rules of the game, without the renderer.

### The profiler fails on two rooms

Confirmed by a run:

```sh
./cmake-build-release-arm64-apple/OpenHotline.app/Contents/MacOS/OpenHotline --profile --room homecoming
```

The rooms `homecoming` and `apartment-14` ended with the error `A sprite depth is missing from the walk render layers`. `profileRooms` in `src/render/Profile.mm` created a `WalkRenderer` once for each room and ignored the result of `run.step()`, which reports a change of the room. One of the reviews confirmed in the debugger that the game moved to another room before the error. The normal game handles this change.

## Where the complexity is

### `WalkSession` is responsible for everything

The header `src/scene/WalkSession.hpp` has 655 lines. One class holds the movement and the collisions of the player, the camera and the crosshair, weapons and executions, dialogs, bosses, the car, the train, the elevators, the rules of separate levels, the interface and the choice of sprites. The implementations lie in 34 files, but they stay methods of one class and see all of its state.

A scripted scene (the van, the biker, the hospital, the mansion) does not exist in the code as a unit. It is spread over nine places:

| What | Where |
|---|---|
| State | `optional` in `WalkRoomState` |
| Pictures | `optional` in `WalkRoom` |
| Rules | private methods of `WalkSession` |
| Creation | the constructor of `WalkSession` |
| Place in the step and what it forbids the player | `stepWorld` |
| Drawing | `appendRoomDraws`, `appendPlayerDraws` |
| Interpolation | `WalkSession::between` |
| Render layers | the constructor of `WalkRenderer` |
| Loading | `WalkRoomBuilder` in `WalkRoomLoader.mm` |

Almost all other remarks follow from this: forty `optional` fields in `WalkRoom.hpp`, the chains of conditions in `stepWorld`, the constructor of `WalkRenderer` with 246 lines, the loader with 2185 lines.

Some files are not named after their contents. `src/scene/SessionHud.cpp` has the interface, and beside it the rules that end a mission (`stageClear`, `objectiveDone`, `completeMission`) and the masks (`wearMask`, `chooseMask`, `stepMask`, `takeStartWeapon`).

### Chains of conditions about scenes

In `stepWorld` (`src/scene/WalkSession.cpp`, lines 296–488), one expression of 17 conditions on line 378 decides whether the player can be controlled. Two lines below, a large part of it repeats with differences. Similar checks follow: whether the player can turn, can attack, can take damage, whether the camera moves. The same family of conditions is in `WalkSession::aimAt` (`src/scene/SessionView.cpp`) and in the argument `.story` inside `stepHud`.

Every scene must add itself to every chain. If it forgets one, the result is a bug like "the crosshair is visible during a scene". The history has tens of such fixes: "Hide the crosshair in scenes", "Keep the view still in scenes and peaceful rooms".

### Full-screen scenes of `WalkRun`

`src/scene/WalkRun.hpp` has eight `std::optional` fields: the results, the title of a part, the title of a chapter, the drive, the walk home, the credits, the rewind, the last ride. At most one is active, but manual code keeps it so in `showsScene`, `closeScenes`, `advance`, `music`, `sounds`, `musicVolume` and `scene`. The project already has a model of the right solution: `FrontEnd` keeps the active screen in a `std::variant` (`src/scene/FrontEnd.hpp`, the field `screen_`).

`WalkRun::advance` repeats the pair `retry_ = player_; retrySteps_ = elapsedSteps_;` five times.

### The main loop

`runWalkApp` in `src/macos/MacApp.mm` is one function of 292 lines. It reads the events, runs the main menu and the pause menu, steps the simulation, controls the sound, saves the progress, changes the window title and the cursor, and draws the frame. Six places switched the mode of the renderer (`showWalkRoom` or `showScenes`), and one of them had the first bug.

### The rest

- **`src/scene/Enemy.cpp`**, 1383 lines: the behavior of the enemies, the bullets, the hits of the player, the choice of sprites, weapons, death and doors in one file. A part is already in `Dog.cpp`, `Gunman.cpp`, `HotelStaff.cpp` and `EnemyRules.cpp`.
- **`src/render/StaticRenderer.mm`**, 1265 lines: seven different renderers in one file, and the name of the file names none of them.
- **Names from the history of the project.** The port began as a walk through a subway station, and the names still say so: `WalkSession`, `WalkRun`, `WalkRoom`, and the test fixture `MetroTest` for the tests of all chapters (247 occurrences).
- **No description of the architecture.** The README explains how to build and how to play, but not how the simulation step works and how to add a scene.

## Tasks

The work has two stages. The tasks themselves, the order of work and the marks of what is done are in a separate file: [Architecture tasks](architecture-tasks.md). The task numbers in this review refer to it.

| Stage | Tasks | What it gives |
|---|---|---|
| 1. Fixes and preparation | 1–7 | The two renderer bugs, the scenes of `WalkRun`, the hold flags in `stepWorld`, the mission rules, the main loop, the drawing of the player, the file of the enemies |
| 2. The main rebuild | 8–15 | The player as a separate entity, a scene as a module with one interface, render layers and a loader split by scene, one file for each renderer, the names, a description of the architecture |

The second stage describes a direction, not a finished design. The scene interface is first tried on two unlike scenes, the van and the hospital. Only then do the other scenes move to it.

## What not to do

- **ECS.** The reason is not the amount of work. ECS is good when many entities are built from repeating parts. Here a room has tens of entities, and the complexity is in one-off scripted scenes and in the order of the rules. With ECS the same conditions move into systems, the order of the rules becomes implicit, and the state that can be copied, on which the checkpoints and the tests rest, becomes more complex. As an example, it would teach how to use a fashionable technique in the wrong place.
- **A class hierarchy of enemies.** An enemy changes its role during the game: after a knockout it becomes unarmed, and when it takes a weapon it gets another behavior (`stepKnockedOut` and `takeArms` in `src/scene/Enemy.cpp`). An object cannot change its class, so inheritance would lie about the model here. A flat structure with the behavior picked by `EnemyKind` is the right solution, not unfinished work.
- **Speed optimization.** The profiler on an Apple M3 Max at 2880 × 1620 shows: the simulation step takes 0.005 ms at the median and 0.054 ms in the worst room, the encoding of a frame 0.017 and 0.065 ms, the GPU 0.327 and 1.121 ms. The budget of a frame at 60 Hz is 16.67 ms. A copy of `WalkSession` on every step and frame (`WalkRun::step`, `WalkSession::between`) is a simple and correct solution with such numbers.

## Where the reviews differed

| Question | First review | Second review | Decision |
|---|---|---|---|
| Renderer bugs | Did not find them | Found both | Task 1 |
| Table of rooms | First, as a cheap task | Last | Done in `0b48df8` |
| Split of `WalkSession` | Do not: the game is finished | Priority 1, five components of the player | Do it completely, and further than the second review: not only the player (task 8), but also scenes as modules (tasks 9 and 10) |
| `Enemy.cpp` | Leave it | Split it into files | Task 7, without a change of the data model |
| `runWalkApp` | Split all of it | Only a common switch of the renderer | Tasks 1 and 5 |
| ECS, inheritance, speed | Not necessary | Not necessary | Both agree, and the goal of exemplary code does not change it |

The first review rejected the large tasks with the argument "the game is finished, it will not pay off". With the goal from the start of this document, the argument does not apply, and stage 2 appeared when it was dropped.
