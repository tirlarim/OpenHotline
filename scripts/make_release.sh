#!/bin/sh
# Packs the macOS app into a disk image for a release, writes the Sparkle appcast that names it, and fills in the text of the release from
# .github/RELEASE_TEMPLATE.md. The game reads appcast.xml from the newest release, see "Releases" in docs/building.md.
#
# Usage: scripts/make_release.sh [build-directory]
#
# The build directory is cmake-build-release-arm64-apple when unset. The address of the releases comes from the feed in
# the Info.plist of the app, and the tag from its version. The Ed25519 key comes from the keychain, account openhotline.
# OPENHOTLINE_SPARKLE_KEY names a file with the private key instead, such as its backup.
# Finder arranges the window of the disk image and opens it for a moment. OPENHOTLINE_DMG_NO_FINDER=1 leaves that out, for
# checks.
# Needs create-dmg and rsvg-convert: brew install create-dmg librsvg
set -eu

fail() {
  printf '%s\n' "$1" >&2
  exit 1
}

root=$(cd "$(dirname "$0")/.." && pwd -P)
build=${1:-$root/cmake-build-release-arm64-apple}
app=$build/OpenHotline.app
plist=$app/Contents/Info.plist
tools=$build/_deps/sparkle-src/bin
[ -f "$plist" ] || fail "No app in $build. Build it first: ./scripts/build.sh release-arm64-apple"
[ -x "$tools/generate_appcast" ] || fail "No Sparkle tools in $tools. Build the app again."
for tool in create-dmg rsvg-convert; do
  command -v "$tool" >/dev/null || fail "There is no $tool. Install it with: brew install create-dmg librsvg"
done

feed=$(/usr/libexec/PlistBuddy -c 'Print :SUFeedURL' "$plist")
case $feed in
  */latest/download/appcast.xml) releases=${feed%/latest/download/appcast.xml} ;;
  *) fail "The app has no feed. Set OPENHOTLINE_RELEASES in cmake/Updates.cmake and build again." ;;
esac
version=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$plist")
tag=v$version
# The tag goes to the newest commit, so the app has to come from it.
commit=$(git -C "$root" rev-parse HEAD)
built=$(/usr/libexec/PlistBuddy -c 'Print :Number' "$app/Contents/Resources/Build.plist" 2>/dev/null || echo unknown)
if [ "$built" != "$(git -C "$root" rev-list --count HEAD)" ]; then
  printf 'Warning: the app is build %s, not the newest commit. Build it again before you publish it.\n' "$built" >&2
fi
# Sparkle installs an update only with a valid signature.
codesign --verify --deep --strict "$app" || fail "The signature of $app is broken. Build it again."

if [ -n "${OPENHOTLINE_SPARKLE_KEY:-}" ]; then
  set -- --ed-key-file "$OPENHOTLINE_SPARKLE_KEY"
else
  set -- --account openhotline
fi

# generate_appcast adds to an appcast that it finds, and the feed should name only this release.
out=$build/release
image=$out/OpenHotline-macOS.dmg
notes=$out/notes.md
mkdir -p "$out"
rm -f "$image" "$out/appcast.xml" "$notes"

work=$(mktemp -d "${TMPDIR:-/tmp}/openhotline-release.XXXXXX")
trap 'rm -rf "$work"' EXIT INT TERM
mkdir "$work/stage"
ditto --norsrc --noextattr "$app" "$work/stage/OpenHotline.app"
# A TIFF with two resolutions keeps the background sharp on a Retina display.
background=$root/resources/packaging/dmg-background.svg
rsvg-convert -w 640 -h 400 "$background" -o "$work/background.png"
rsvg-convert -w 1280 -h 800 "$background" -o "$work/background@2x.png"
tiffutil -cathidpicheck "$work/background.png" "$work/background@2x.png" -out "$work/background.tiff" 2>/dev/null
# The places of the icons are the frames in the background. The window is higher than it by its title bar.
if [ "${OPENHOTLINE_DMG_NO_FINDER:-0}" = 1 ]; then finder=--skip-jenkins; else finder=; fi
create-dmg --volname OpenHotline --background "$work/background.tiff" \
  --window-pos 200 160 --window-size 640 428 --icon-size 112 --text-size 13 \
  --icon OpenHotline.app 170 184 --hide-extension OpenHotline.app --app-drop-link 470 184 \
  --format ULFO --filesystem APFS --no-internet-enable $finder "$image" "$work/stage" >"$work/create-dmg.log" 2>&1 || {
  tail -n 30 "$work/create-dmg.log" >&2
  fail "create-dmg could not make the disk image."
}
hdiutil verify -quiet "$image" || fail "The disk image is damaged."
"$tools/generate_appcast" "$@" --download-url-prefix "$releases/download/$tag/" --link "$releases/tag/$tag" "$out"
# With another key generate_appcast only warns and leaves the update unsigned, which Sparkle would refuse.
if ! grep -q 'sparkle:edSignature=' "$out/appcast.xml"; then
  rm -f "$out/appcast.xml"
  fail "The key does not match SUPublicEDKey of the app, see cmake/SparklePublicKey.txt."
fi

size=$(stat -f %z "$image" | awk '{ printf "%.1f", $1 / 1048576 }')
sed -e "s|{{TAG}}|$tag|g" -e "s|{{SIZE}}|$size|g" "$root/.github/RELEASE_TEMPLATE.md" >"$notes"
! grep '{{' "$notes" >&2 || fail "The script does not know these fields of .github/RELEASE_TEMPLATE.md."

printf '%s\n%s\n%s\n' "$image" "$out/appcast.xml" "$notes"
# --target keeps the tag at the commit of the build, and GitHub refuses it when the commit is not pushed.
printf 'Publish them with: gh release create %s --target %s --title "OpenHotline %s" --notes-file "%s" "%s" "%s"\n' \
  "$tag" "$commit" "$tag" "$notes" "$image" "$out/appcast.xml"
