# OpenHotline

OpenHotline is a native macOS viewer and walk-through for GMX rooms. The [macOS migration roadmap](ROADMAP.md) tracks the remaining work.

## Build the macOS target

Use Apple Silicon, macOS 26 or later, and Xcode with its Metal Toolchain component. The vcpkg preset also needs `VCPKG_ROOT`, CMake 4.4 or later, Ninja, and access to the repositories listed in `.gitmodules` and `vcpkg-configuration.json`. CMake downloads the pinned SDL3 and GLM releases on the first configure.

```sh
git submodule update --init --recursive
cmake --preset release-arm64-apple
cmake --build --preset release-arm64-apple
ctest --test-dir cmake-build-release-arm64-apple --output-on-failure
```

The build writes `cmake-build-release-arm64-apple/OpenHotline.app`.

## Walk through The Metro

Clone the GMX project once for local assets. OpenHotline reads the resources directly from this checkout.

```sh
git clone --depth 1 https://github.com/Pi0h1/HotlineMiami.gmx.git external/HotlineMiami.gmx
open cmake-build-release-arm64-apple/OpenHotline.app
```

The app starts at the station entrance. Walk with **WASD** or the **arrow keys**, aim with the **mouse**, and hold **Shift** to look further. Press **E** near the stairs to change floors or near the car to travel between the station and the alley. The window title shows the available destination.

Walk into an ordinary door to push it open. Locked doors on the lower floor and in the alley block movement. Door angles and swing speeds persist when leaving and returning to a room.

Use `--static` to inspect the full room. The command-line entry point can capture it at 640 × 512 or use the saved 480 × 270 GMX camera.

```sh
app=./cmake-build-release-arm64-apple/OpenHotline.app/Contents/MacOS/OpenHotline
"$app" --capture metro-entrance.png
"$app" --camera --capture metro-camera.png
```

Pass `--static --room PATH` to inspect another GMX room. The walk-through supports `rmTrainstationEntrance.room.gmx`, `rmTrainstationDownstairs.room.gmx`, and `rmAlley.room.gmx`. It uses the room's collision bounds and presents the world through a following camera. NPCs and story events are static in this milestone.

## Project map

| Path | Contents |
| --- | --- |
| [`src/App.cpp`](src/App.cpp) | Command-line options and mode selection |
| [`src/scene/GmxScene.mm`](src/scene/GmxScene.mm) | GMX rooms, sprite frames, collision bounds, and Metro room links |
| [`src/scene/WalkSession.cpp`](src/scene/WalkSession.cpp) | Fixed-step movement, collision, and camera |
| [`src/scene/Door.cpp`](src/scene/Door.cpp) | Door rotation, player contact, and furniture rebounds |
| [`src/render/`](src/render) | Metal 4 shaders, room layers, and player rendering |
| [`src/macos/MacApp.mm`](src/macos/MacApp.mm) | SDL window, input, and Metal presentation |
| `external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/` | Local asset checkout with `rooms/`, `objects/`, `sprites/`, and `background/` |
| [`tests/MetroWalk.cpp`](tests/MetroWalk.cpp) | Movement, wall collision, room links, and camera checks with the local GMX rooms |

A C++26 application using CMake, precompiled headers and Conan
2 by default, with optional vcpkg compatibility and selectable Apple Clang or
Homebrew LLVM stable/trunk toolchains.

## Conan 2

Use the system-installed Conan 2.35.0 (LLVM 23 needs Conan 2.33 or newer)
and CMake 4.4 or newer. Authenticate the private `tlr-private` remote before the
first build; Conan downloads the private TLR
recipes and their sources from Cloudsmith when they are absent from the cache.

Select one stable compiler preset (Apple Clang is supported for headers only):

```sh
python3 external/cmake-helpers/conan/install.py --preset debug-native-apple-conan
cmake --fresh --preset debug-native-apple-conan
cmake --build --preset debug-native-apple-conan
ctest --test-dir cmake-build-debug-native-apple-conan --output-on-failure
```

Set `CONAN` to an explicit Conan executable if it is not on PATH.
Conan presets cover native/arm64/x86_64 and Debug/Release/RelWithDebInfo.
Their build directories are independent of the existing vcpkg presets.
The runtime baseline is macOS 26.0; compiler and SDK are resolved when installing.
The installed Apple SDK and LLVM keg must stay available for a configured build.

## Requirements

- macOS on Apple Silicon;
- CMake 4.4 or newer and Ninja;
- vcpkg through `VCPKG_ROOT`;
- GitHub access to the private `tirlarim/cmake-helpers` repository and vcpkg registry.

```sh
xcode-select --install
brew install cmake ninja llvm lld
```

LLVM trunk follows the same coexistence model and contains Clang,
`clang-scan-deps`, LLD, and the trunk libc++ runtimes:

```sh
brew tap tirlarim/llvm-trunk
brew install --HEAD tirlarim/llvm-trunk/llvm-trunk
```

The presets resolve exact Cellar paths; the compiler currently selected by
`PATH`, `ccache`, or `brew link` does not affect them.

Shared presets, toolchains, vcpkg triplets, and compiler setup come from the
pinned `cmake-helpers` submodule; this project does not keep local copies.

## Build

Choose one preset family:

```sh
cmake --preset debug-native-apple
cmake --preset debug-native-llvm
cmake --preset debug-native-llvm-trunk
cmake --preset debug-arm64-llvm-trunk
cmake --preset debug-x86_64-llvm
cmake --preset debug-x86_64-apple
```

Then use the preset with the same name, for example:

```sh
cmake --build --preset debug-x86_64-apple
./cmake-build-debug-x86_64-apple/openhotline
```

The public preset matrix contains LLVM stable and Apple Clang for `native`,
`arm64`, and `x86_64`, plus LLVM trunk for `native` and `arm64`. Every
combination has `Debug`, `Release`, and `RelWithDebInfo`: 24 configure presets
with matching build presets. The installed trunk compiler contains only the
AArch64 backend, so its x86_64 presets are hidden.

### Compile-time trace

Create one chronological Perfetto timeline from a clean LLVM trunk build:

```sh
build_preset=debug-native-llvm-trunk
trace_dir="cmake-build-${build_preset}/CMakeFiles/project_core.dir"
cmake --preset "$build_preset" --log-level=WARNING
find "$trace_dir" -type f -name '*.json' \
  ! -name CXXDependInfo.json ! -name CXXModules.json -exec trash {} +
cmake --build --preset "$build_preset" \
  --target project_core --clean-first -- --quiet
./external/cmake-helpers/scripts/merge_clang_time_traces.py "$trace_dir" \
  --output "cmake-build-${build_preset}/project-core-clang-trace.json"
```

`enable_clang_time_trace(project_core)` directly enables trace generation for
Clang builds; there is no cache toggle or separate trace preset. The shared
merger orders tracks by compiler start time, rejects traces mixed from separate
build sessions, and emits a minified JSON file for
[Perfetto UI](https://ui.perfetto.dev/).

Each public compiler/architecture pair has its own vcpkg triplet and installed
tree, which prevents architecture or ABI mixing between Apple Clang and the two
Homebrew LLVM channels.

The unsuffixed `*-native-llvm` preset names remain backward-compatible aliases
for LLVM stable. LLVM trunk always has the explicit `-llvm-trunk` suffix.

List all configure and build presets with:

```sh
cmake --list-presets
cmake --build --list-presets
```

Known-good paths, template workarounds, and limitations that should wait for an
upstream fix are indexed in [docs/compiler-notes](docs/compiler-notes/README.md).
