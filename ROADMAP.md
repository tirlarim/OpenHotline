# OpenHotline roadmap

OpenHotline is a native macOS C++ project. The migration replaces GameMaker runtime services with C++ and the macOS stack. SDL3 owns the window and input. Metal 4 renders the scene. AVAudioEngine handles playback. Objective-C++ connects the Apple APIs to the C++ code.

## Current status

| Work | State |
| --- | --- |
| Audit of GameMaker Studio 1.4 and Windows DLL usage | Complete |
| C++ repository and CMake scaffold | Complete |
| Native app bundle, static GMX loader, and Metal renderer | Implemented |
| M1 static room frame | Complete |
| M2 scene data and C++ runtime | The Metro walk-through, dynamic doors, melee AI, navigation and player melee combat implemented |
| Playable scenarios, audio, effects, and release packaging | Planned |

The audit covers the GameMaker Studio 1.4 project at commit `d7dc51008f3cfe7e9dcf4def6b7b9e809a0a9362`. It found 425 standalone GML scripts, 861 objects with event definitions, and 159 rooms configured at 60 steps per second. [Audited source tree](https://github.com/Pi0h1/HotlineMiami.gmx/tree/d7dc51008f3cfe7e9dcf4def6b7b9e809a0a9362/Source/GameMaker%20Studio%201.4)

## M1 · One static scene in a native app

- [x] **Create the macOS bundle.** Configure SDL3, the Apple frameworks, and Metal shader compilation. The target is arm64 on macOS 26 or later.
- [x] **Implement static GMX loading and rendering.** Read the camera, background, tiles, and sprite instances into a C++ scene. Draw it at the camera's logical resolution and present it through SDL3 and Metal 4.
- [x] **Validate a reference scene.** Use `rmTrainstationEntrance.room.gmx` from revision `d7dc51008f3cfe7e9dcf4def6b7b9e809a0a9362`. The full room is 640 × 512 and the saved camera is 480 × 270 at (0, 0). The entrance and downstairs captures matched a CPU composite of the GMX tiles, sprite frames, and static shadows pixel for pixel. The camera capture matched the corresponding full-room crop on an Apple M3 Max with Metal API Validation enabled. [Capture commands](README.md#walk-through-the-metro)

**Complete when** the native app displays the selected static room and a capture is available for review. [Build instructions](README.md#build-the-macos-target)

## M2 · Scene data and C++ runtime

- [x] **Walk The Metro.** Load collision bounds and player frames from GMX. Support fixed-step keyboard movement, a following camera, and travel between the entrance, lower floor, and alley.
- [ ] Expand the loader across rooms with different cameras, tile layers, transforms, and instance properties. Report unsupported fields with their resource paths.
- [ ] Separate room and object data from running instances. Implement room entry and exit, instance creation and destruction, and the event phases used by the source. Include timers and object inheritance where the first reviewed behavior uses them.
- [ ] Extend the 60 Hz walk-through loop to the gameplay runtime and add SDL controller input.

**Complete when** a recorded input sequence can be replayed and the room's expected state and event order can be checked at each step.

## M3 · First playable scenario

The [Metro feature checklist](metro-features-todo.md) defines the implementation order, GMX reference files, and acceptance scenarios for this milestone.

- [ ] Read the relevant GML scripts and object events together. Port each behavior to C++ in reviewable changes.
- [ ] Add movement and the collision queries the scenario exercises. Use the source's mask and grid behavior as a technical reference for collision queries and pathfinding.
- [ ] Verify room transitions, restart, and checkpoint state. Add separate scenarios as coverage grows.

**Complete when** the team can play a scenario from start to finish, restart it, and reproduce its expected transitions from recorded input.

## M4 · Native audio

- [ ] Implement separate music and effects paths through AVAudioEngine. Stream music and reuse player nodes for short effects. Decode Vorbis to PCM in the resource pipeline if the runtime file reader cannot open the source format.
- [ ] Verify loop boundaries, simultaneous effects, gain changes, fades, and behavior on room restart.

**Complete when** captured mixer output confirms event timing, the loop boundary, and the intended gain changes on known test signals.

## M5 · Rendering effects and broader coverage

- [ ] Map GameMaker surfaces to offscreen Metal textures. Add the blend modes needed by each effect and verify intermediate passes.
- [ ] Add lighting and later effects one at a time. Keep frame comparisons at a fixed logical resolution before Retina scaling.
- [ ] Add rooms and scenarios in batches. Track unsupported operations discovered during the work and keep the current milestone status in this file.

**Complete when** frame captures and scenario checks cover the required scene features and interactions.

## M6 · Platform services and distribution

- [ ] Write settings and saves to the macOS application data location. Version C++ checkpoint data.
- [ ] Verify controller axes, triggers, and rumble through SDL3. Integrate Steam through the macOS Steamworks SDK if it is needed for distribution.
- [x] Package the app bundle with its shaders and game resources.
- [x] Build editable room JSON into packed FlatBuffers for the app bundle.
- [x] Package all images in one atlas, a lossless RGBA8 array texture in KTX2.
- [x] Keep the objects, sprites, fonts and sounds in JSON and bake them like the rooms. Only the importer reads GMX files.
- [ ] Verify launch, rendering, input, audio, saves, and restart on a clean Apple Silicon Mac.

**Complete when** the packaged app passes the clean-machine checks and the build and test instructions match the release.

## Platform replacement reference

| Legacy dependency or API | Native replacement |
| --- | --- |
| GameMaker window, keyboard, and mouse | SDL3 |
| `GMXInput.dll` | SDL3 Gamepad and rumble |
| GameMaker drawing, surfaces, and blend modes | Metal 4 via the SDL window's `CAMetalLayer` |
| GameMaker music streams and sound effects | AVAudioEngine, AVAudioFile, and player nodes |
| GameMaker step clock, instances, and room events | C++ fixed-step simulation and instance lifecycle |
| GameMaker saves and working-directory settings | C++ serialization and the macOS application data directory |
| `Steamworks.dll` | Optional macOS Steamworks SDK integration |
| Alienware lighting, scheduler, and legacy capture hooks | Outside the initial milestones |

The GMX music wrapper uses GameMaker for streaming, loops, and gain. These operations define the initial scope of the native audio adapter. [Audited music wrapper](https://github.com/Pi0h1/HotlineMiami.gmx/blob/d7dc51008f3cfe7e9dcf4def6b7b9e809a0a9362/Source/GameMaker%20Studio%201.4/scripts/sxeasy_play.gml)
