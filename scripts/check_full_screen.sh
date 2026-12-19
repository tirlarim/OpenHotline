#!/bin/sh
# Finds out whether this macOS still shows purple stripes over the game in full screen.
# No capture of the screen shows them, so this counts the errors of the display in the log of the kernel.
# The game opens in full screen several times and takes turns with Finder. See docs/macos-workarounds.md.
set -eu

rounds=${1:-3}
switches=5
pattern='Decomp fail'

root=$(cd "$(dirname "$0")/.." && pwd -P)
app=$root/cmake-build-release-arm64-apple/OpenHotline.app
game=$app/Contents/MacOS/OpenHotline

if [ ! -x "$game" ]; then
  echo "Build the game first: ./scripts/build.sh release-arm64-apple" >&2
  exit 2
fi
if pgrep -f 'OpenHotline.app/Contents/MacOS/OpenHotline' >/dev/null; then
  echo "Close the game first" >&2
  exit 2
fi

pid=
trap '[ -z "$pid" ] || kill "$pid" 2>/dev/null || true' EXIT INT TERM

# Plays one round with the given options and prints the number of errors.
play() {
  start=$(date '+%Y-%m-%d %H:%M:%S')
  SDL_AUDIO_DRIVER=dummy "$game" --room bomb-house --full-screen "$@" >/dev/null 2>&1 &
  pid=$!
  sleep 5
  for _ in $(seq "$switches"); do
    open -a Finder
    sleep 1
    open -a "$app"
    sleep 1
  done
  if ! kill "$pid" 2>/dev/null; then
    echo "The game has ended too early" >&2
    exit 1
  fi
  wait "$pid" || true
  pid=
  sleep 2
  /usr/bin/log show --start "$start" --style compact --predicate "process == \"kernel\" AND eventMessage CONTAINS \"$pattern\"" | grep -c "$pattern" || true
}

echo "macOS $(sw_vers -productVersion) ($(sw_vers -buildVersion)), $(sysctl -n machdep.cpu.brand_string)"
echo "Do not touch the mouse and the keyboard, and do not record the screen."
plain=0
compressed=0
for round in $(seq "$rounds"); do
  errors=$(play)
  plain=$((plain + errors))
  echo "Round $round, as the game ships: $errors errors"
  errors=$(play --compress-frames)
  compressed=$((compressed + errors))
  echo "Round $round, with compressed frames: $errors errors"
done

if [ "$plain" -gt 0 ]; then
  echo "BROKEN: the workaround does not help on this macOS."
  exit 1
fi
if [ "$compressed" -gt 0 ]; then
  echo "KEEP THE WORKAROUND: this macOS still fails to unpack compressed frames."
else
  echo "MAYBE FIXED: no errors with compressed frames. Check by eye before you remove the workaround, as docs/macos-workarounds.md says."
fi
