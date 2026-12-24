#!/bin/sh
# Copies the libraries and the CMake helpers of the same author into external/. Their own repositories are private, so
# everybody else builds from these copies.
#
#   scripts/sync-external.sh
#
# Change the code in those repositories, push it and run this script. It replaces the copies.
set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
libs_url=${TLR_LIBS_URL:-git@github.com:tirlarim/tirlarim-libs-cpp.git}
helpers_url=${CMAKE_HELPERS_URL:-git@github.com:tirlarim/cmake-helpers.git}

libs="backtrace logger random traitify types"

# What the presets, the toolchains, the triplets and CMakeLists.txt need. The other helpers are not copied.
helpers="
LICENSE
cmake/ClangProjectSetup.cmake
cmake/ClangTimeTrace.cmake
cmake/CpuTuningFlags.cmake
cmake/NativeVcpkg.cmake
cmake/StacktraceHelpers.cmake
cmake/TargetFlags.cmake
cmake/toolchains/apple-clang.cmake
cmake/toolchains/brew-llvm.cmake
cmake/toolchains/brew-llvm-only.cmake
cmake/toolchains/brew-llvm-stable.cmake
cmake/toolchains/brew-llvm-trunk.cmake
cmake/toolchains/vcpkg-osx-platform.cmake
cmake/vcpkg-triplets/TrackActiveMacosSdk.cmake
cmake/vcpkg-triplets/arm64-osx-apple.cmake
cmake/vcpkg-triplets/arm64-osx-llvm.cmake
cmake/vcpkg-triplets/arm64-osx-llvm-trunk.cmake
cmake/vcpkg-triplets/arm64-osx-toolchain-common.cmake
cmake/vcpkg-triplets/x64-osx-apple.cmake
cmake/vcpkg-triplets/x64-osx-llvm.cmake
cmake/vcpkg-triplets/x64-osx-llvm-trunk.cmake
cmake/vcpkg-triplets/x64-osx-toolchain-common.cmake
presets/macos-headers.json
scripts/merge_clang_time_traces.py
"

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

git clone --quiet --depth 1 "$libs_url" "$work/libs"
git clone --quiet --depth 1 "$helpers_url" "$work/helpers"

dest="$root/external/tirlarim-libs"
for lib in $libs; do
  rm -rf "${dest:?}/$lib"
  mkdir -p "$dest/$lib"
  git -C "$work/libs" archive HEAD "$lib" | tar -x -C "$dest"
  # These two files need the private repositories, and only the work on the library itself needs them.
  rm -f "$dest/$lib/CMakePresets.json" "$dest/$lib/vcpkg-configuration.json"
  # vcpkg builds a port again when a file beside its portfile changes. The sources lie elsewhere, so this file stands
  # for them.
  git -C "$work/libs" rev-parse "HEAD:$lib" >"$dest/ports/$lib/source-tree"
done
git -C "$work/libs" rev-parse HEAD >"$dest/REVISION"

dest="$root/external/cmake-helpers"
rm -rf "$dest"
for file in $helpers; do
  mkdir -p "$(dirname "$dest/$file")"
  cp "$work/helpers/$file" "$dest/$file"
done
git -C "$work/helpers" rev-parse HEAD >"$dest/REVISION"

printf 'Copied tirlarim-libs-cpp %s and cmake-helpers %s.\n' \
  "$(cut -c1-12 "$root/external/tirlarim-libs/REVISION")" \
  "$(cut -c1-12 "$root/external/cmake-helpers/REVISION")"
