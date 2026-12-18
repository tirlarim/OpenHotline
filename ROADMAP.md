# OpenHotline roadmap

OpenHotline is a native macOS C++ project. The migration replaces GameMaker runtime services with C++ and the macOS stack. SDL3 owns the window and input. Metal 4 renders the scene. AVAudioEngine handles playback. Objective-C++ connects the Apple APIs to the C++ code. Use project-owned content for the scene and audio fixtures.

## Current status

| Work | State |
| --- | --- |
| Audit of GameMaker Studio 1.4 and Windows DLL usage | Complete |
| C++ repository and CMake scaffold | Complete |
| Native app bundle, static GMX loader, and Metal renderer | Verified on the Service Bay synthetic fixture |
| M1 visual validation | Awaiting a project-owned GMX scene and its expected frame |
| M2 scene data and C++ runtime | Planned after M1 |
| Playable scenarios, audio, effects, and release packaging | Planned |

The audit covers the GameMaker Studio 1.4 project at commit `d7dc51008f3cfe7e9dcf4def6b7b9e809a0a9362`. It found 425 standalone GML scripts, 861 objects with event definitions, and 159 rooms configured at 60 steps per second. [Audited source tree](https://github.com/Pi0h1/HotlineMiami.gmx/tree/d7dc51008f3cfe7e9dcf4def6b7b9e809a0a9362/Source/GameMaker%20Studio%201.4)

## M1 · One static scene in a native app

This is the first implementation milestone. Keep the scene static so that the PNG can reveal errors in data loading, placement, and drawing order.

- [x] **Create the macOS bundle.** Add SDL3, the Apple frameworks, and shader compilation to the generated CMake project. Create the SDL window with a `CAMetalLayer`, initialize a Metal 4 queue, and present a frame. The target is arm64 on macOS 26 or later.
- [x] **Define a renderer test input.** Make a small GMX-format fixture with a camera rectangle, a background, tiles, and overlapping sprite instances. Include a sprite with a nonzero origin. Read just the static fields needed to build a C++ scene, including source rectangles, transforms, visibility, and depth.
- [x] **Render and inspect the fixture.** Load its PNG textures and render to a texture at the logical scene resolution. Present that texture in the SDL window and save the logical frame as a PNG. Check frame selection, sprite origins, draw order, alpha, and scaling on Retina.
- [x] **Document the build.** Record the CMake preset, configure and build commands, bundle location, and command that captures the frame. Verify the steps from a fresh checkout. The generated vcpkg preset currently uses a private build-helper submodule and package registry. Include the access prerequisites in the build instructions if those dependencies are still in use.

- [ ] **Record the reference input.** Identify the project-owned GMX room, resource revision, camera or viewport, and reference PNG before changing the renderer. Use the textures and placement data provided with that scene.
- [ ] **Validate the reference frame.** Capture the Metal output at the same logical resolution as the reference PNG. Compare the camera, tile crops, sprite origins, layer order, and pixel values. Record and investigate each mismatch against the scene data and runtime behavior.

**Complete when** the recorded reference scene runs in the native app and its capture has been compared with the supplied reference PNG. Attach the input revision, output, and image difference to the review.

**Renderer check.** Metal 4 presented the synthetic Service Bay fixture on an Apple M3 Max with API Validation enabled. Its 352 × 224 capture matched a CPU composition of that fixture at 78,846 of 78,848 pixels. The two differing samples were close to a texel boundary on rotated case sprites. [Build and fixture commands](README.md#build-and-verify-the-renderer)

## M2 · Scene data and C++ runtime

- [ ] Expand the loader across fixture rooms with different cameras, tile layers, transforms, and instance properties. Report unsupported fields with their resource paths.
- [ ] Separate room and object data from running instances. Implement room entry and exit, instance creation and destruction, and the event phases used by the source. Include timers and object inheritance where the first reviewed behavior uses them.
- [ ] Run gameplay at 60 fixed steps per second, independently of display refresh. Route SDL keyboard, mouse, and controller input through the C++ input layer.

**Complete when** a recorded input sequence can be replayed and the fixture's expected state and event order can be checked at each step.

## M3 · First playable scenario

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
- [ ] Add scenarios and scene fixtures in batches. Track unsupported operations discovered during the work and keep the current milestone status in this file.

**Complete when** frame captures and scenario checks cover the required scene features and interactions.

## M6 · Platform services and distribution

- [ ] Write settings and saves to the macOS application data location. Version C++ checkpoint data.
- [ ] Verify controller axes, triggers, and rumble through SDL3. Integrate Steam through the macOS Steamworks SDK if it is needed for distribution.
- [ ] Package the app bundle with its shaders and resources. Verify launch, rendering, input, audio, saves, and restart on a clean Apple Silicon Mac.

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
