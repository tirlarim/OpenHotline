# Building

Use Apple Silicon, macOS 26 or later, Xcode with its Metal Toolchain component, CMake 4.4 or later, and Ninja. The vcpkg preset also needs `VCPKG_ROOT`. CMake downloads the pinned SDL3, GLM, and Dear ImGui releases on the first configure.

```sh
./scripts/build.sh release-arm64-apple
ctest --test-dir cmake-build-release-arm64-apple --output-on-failure
```

The Git checkout includes the images, sounds and music in [`resources/`](../resources/README.md). Use the [GMX importer](../resources/README.md#import-from-the-original-game) to add resources from the original GameMaker project.

The build writes `cmake-build-release-arm64-apple/OpenHotline.app` with everything that the game needs in `Contents/Resources/Game`. The app loads these files regardless of its working directory.

All images go into one atlas, `atlas.ktx2`: a lossless KTX2 array texture with pages of 1024 × 1024 pixels. The packer leaves out the transparent edges and keeps equal pictures once, so more than 5000 images fit into 12 pages. The images stay RGBA8, because pixel art shows the errors of block compression such as ASTC or BC7.

CTest discovers the GoogleTest cases in [`tests/`](../tests), checks the command-line help and the importer, and captures a frame offscreen. CMake fetches GoogleTest only with `BUILD_TESTING` enabled. The tests play the packed rooms and skip them if the images and sounds are absent.

## iPad

The iPad needs Metal 4, which means an M1 or newer chip, and iPadOS 26 or later. Xcode signs the app: sign in to Xcode with an Apple account once. The iPad app takes the packed images, sounds and music from the macOS build, so build that first:

```sh
./scripts/build.sh release-arm64-apple
./scripts/build.sh release-arm64-ipados
xcrun devicectl device install app --device <name or UDID> cmake-build-release-arm64-ipados/Release-iphoneos/OpenHotline.app
```

The preset uses the Xcode generator, because Xcode creates the certificate and the profile and registers a connected iPad. The team comes from the account that Xcode last used, or from `OPENHOTLINE_DEVELOPMENT_TEAM`. A free account signs an app for seven days, and the iPad starts it only after **Settings → General → VPN & Device Management** trusts the developer. [`build.sh`](../scripts/build.sh) configures the iPad build before each build, because Xcode would configure it again in an environment where vcpkg cannot build the tools for the Mac.

## Releases

The macOS app checks for updates with [Sparkle](https://sparkle-project.org), which the build downloads. It reads `appcast.xml` from the newest release on GitHub, and the appcast names the archive of the app in that release. `OPENHOTLINE_RELEASES` in [`cmake/Updates.cmake`](../cmake/Updates.cmake) is the page of the releases, and without it the app has no check. The repository has to be public: Sparkle has no login, and GitHub answers 404 for the files of a private one. Until then the daily check fails without a word, and **Check for Updates…** shows an error. The iPad app does not check for updates.

Sparkle asks on the second start of the game whether to check by itself, and then checks once a day. An update that it finds waits until the player is in a menu and the game is in front, because the player cannot click a window during the game. **Check for Updates…** in the menu of the app checks at once.

To make a release:

1. Raise the version in `project()` of [`CMakeLists.txt`](../CMakeLists.txt). Sparkle offers only a higher version than the one that runs, so the builds of the same version never ask for an update.
2. Commit and push, then build and test the release preset, as above.
3. Run the script. It needs `brew install create-dmg librsvg`. It packs the disk image `OpenHotline-macOS.dmg` with [this background](../resources/packaging/dmg-background.png), writes `appcast.xml` and the text of the release, `notes.md`, beside it in `cmake-build-release-arm64-apple/release/`, and prints the `gh release create` command that publishes them under the tag `v<version>`. The text comes from [`.github/RELEASE_TEMPLATE.md`](../.github/RELEASE_TEMPLATE.md):

   ```sh
   ./scripts/make_release.sh
   ```

Do not mark the release as a pre-release, because `latest/download` skips those. The script signs the update with the Ed25519 key in the keychain, account `openhotline`, and its public half is [`cmake/SparklePublicKey.txt`](../cmake/SparklePublicKey.txt). The first run asks for the password of the keychain. On another Mac, give the backup of the private key to the script as `OPENHOTLINE_SPARKLE_KEY=<file>`. The script stops when the key does not match the app, because Sparkle refuses an update without a valid signature.

To check the whole way without GitHub, run `./scripts/check_update.py` after an update of Sparkle or a change of the signature. It lets a copy of the built app update itself from a release that only this Mac serves, and makes sure that a changed archive is refused. With `--by-hand` you press the buttons of Sparkle yourself.

The app is signed ad hoc, without a Developer ID. On another Mac, Gatekeeper blocks the downloaded app at its first start until the player allows it in **System Settings → Privacy & Security**. Sparkle takes the quarantine off an update that it has checked, so the updates start without that question. The player has to move the app out of the downloads first, for example to Applications: macOS runs a downloaded app from a temporary place that Sparkle cannot write to.

## Presets

The presets, toolchains and vcpkg triplets come from [`external/cmake-helpers`](../external/README.md). Every preset builds with vcpkg, with Apple Clang (`*-apple`), Homebrew LLVM (`*-llvm`) or LLVM trunk (`*-llvm-trunk`), for `native`, `arm64` or `x86_64`, as `debug`, `release` or `relwithdebinfo`. The game needs Metal 4, so it runs only from a `native` or `arm64` build. Pass any preset to the build script:

```sh
./scripts/build.sh debug-arm64-llvm
```

List all of them with:

```sh
cmake --list-presets
```

The LLVM presets need Homebrew LLVM, and the trunk presets LLVM trunk. The trunk compiler has only the AArch64 backend, so its `x86_64` presets are hidden:

```sh
brew install cmake ninja llvm lld
brew tap tirlarim/llvm-trunk
brew install --HEAD tirlarim/llvm-trunk/llvm-trunk
```

The presets resolve exact Cellar paths, so the compiler that `PATH`, `ccache` or `brew link` selects does not affect them. Each compiler and architecture has its own vcpkg triplet and installed tree, so Apple Clang and the two LLVM channels never mix.

### Compile-time trace

`enable_clang_time_trace(project_core)` turns on the trace of every Clang build. Create one Perfetto timeline from a clean LLVM trunk build:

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

The merger orders the tracks by the start of each compiler, rejects traces of separate builds, and writes one JSON file for [Perfetto UI](https://ui.perfetto.dev/).
