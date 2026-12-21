#!/bin/sh
# Quiet build: one line on success, only the errors on failure.
# The complete output is always in <build-directory>/build.log.
set -eu

max_lines=60

if [ "$#" -lt 1 ]; then
  printf 'Usage: %s <preset | build-directory> [target...]\n' "$0" >&2
  exit 2
fi

root=$(cd "$(dirname "$0")/.." && pwd -P)
cd "$root"

preset=${1%/}
preset=${preset##*/}
preset=${preset#cmake-build-}
build_dir=cmake-build-$preset
log=$build_dir/build.log
shift

# Keeps the errors of a build log. Drops compiler command lines, warnings,
# include chains, repeated errors, and notes that point outside the project.
extract_errors() {
  awk -v root="$root/" -v build="$root/$build_dir/" '
    function show(line,  at) {
      while ((at = index(line, root)) > 0)
        line = substr(line, 1, at - 1) substr(line, at + length(root))
      sub(/\/Applications\/Xcode[^ ]*\.sdk\/usr\/include\//, "<sdk>/", line)
      print (length(line) > 300 ? substr(line, 1, 300) "..." : line)
    }
    skip_command { skip_command = 0; next }
    /^FAILED: / { show($0); skip_command = 1; keep = 1; in_error = 0; next }
    /^In file included from / || /^ +from .*[:,]$/ { next }
    /^[0-9]+ (warning|error)s?( and [0-9]+ errors?)? generated\.?$/ { next }
    /^ninja: build stopped/ { next }
    /^-- / || /^\[[0-9]+\/[0-9]+\]/ || /^CMake (Deprecation )?Warning/ { keep = 0; in_error = 0; next }
    /^CMake Error/ { keep = 1; in_error = 0; show($0); next }
    /(^|[: ])(fatal )?error: / {
      # One bad template argument fails at many library lines: show each message once.
      key = $0
      if (index($0, root) != 1) sub(/^.*error: /, "", key)
      in_error = keep = !seen[key]++
      if (keep) show($0)
      next
    }
    /(^|: )warning: / { in_error = keep = 0; next }
    /: note: / {
      keep = in_error && index($0, root) == 1 && index($0, build) != 1
      if (keep) show($0)
      next
    }
    keep { show($0) }
  ' "$log"
}

fail() {
  status=$1
  printf 'BUILD FAILED (exit %s). Full log: %s\n' "$status" "$log"
  errors=$(extract_errors)
  if [ -z "$errors" ]; then
    errors=$(tail -n 30 "$log")
  fi
  printf '%s\n' "$errors" | head -n "$max_lines"
  total=$(printf '%s\n' "$errors" | wc -l)
  if [ "$total" -gt "$max_lines" ]; then
    printf '... %s more lines of errors in the log\n' "$((total - max_lines))"
  fi
  exit "$status"
}

if [ ! -f "$build_dir/CMakeCache.txt" ] && ! cmake --list-presets 2>&1 | grep -qF "\"$preset\""; then
  printf 'Unknown preset "%s"; see cmake --list-presets\n' "$preset" >&2
  exit 2
fi

start=$(date +%s)
mkdir -p "$build_dir"
: >"$log"

# Xcode would configure the iPad build again in its own environment, where vcpkg cannot build for the Mac. So the
# project has no step that configures it, and the script configures it before every build.
if [ ! -f "$build_dir/CMakeCache.txt" ] || grep -q '^CMAKE_GENERATOR:INTERNAL=Xcode$' "$build_dir/CMakeCache.txt"; then
  cmake --preset "$preset" >>"$log" 2>&1 || fail "$?"
fi

if [ "$#" -gt 0 ]; then
  set -- --target "$@"
fi
if grep -q '^CMAKE_GENERATOR:INTERNAL=Xcode$' "$build_dir/CMakeCache.txt"; then
  # The iPad build: Xcode may create the certificate and the profile, and register a connected device.
  set -- "$@" -- -quiet -allowProvisioningUpdates -allowProvisioningDeviceRegistration
else
  set -- "$@" -- --quiet
fi
cmake --build "$build_dir" "$@" >>"$log" 2>&1 || fail "$?"

warnings=$(grep -E '(^|: )warning: ' "$log" | sort -u | wc -l | tr -d ' ')
printf 'BUILD OK (%ss' "$(($(date +%s) - start))"
if [ "$warnings" -gt 0 ]; then
  printf ', warnings: %s, see %s' "$warnings" "$log"
fi
printf ')\n'
