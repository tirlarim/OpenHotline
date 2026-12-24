#!/bin/sh
# Packs the macOS app for a release, writes the Sparkle appcast that names it, and fills in the text of the release from
# .github/RELEASE_TEMPLATE.md. The game reads appcast.xml from the newest release, see "Releases" in docs/building.md.
#
# Usage: scripts/make_release.sh [build-directory]
#
# The build directory is cmake-build-release-arm64-apple when unset. The address of the releases comes from the feed in
# the Info.plist of the app, and the tag from its version. The Ed25519 key comes from the keychain, account openhotline.
# OPENHOTLINE_SPARKLE_KEY names a file with the private key instead, such as its backup.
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
archive=$out/OpenHotline-macOS.zip
notes=$out/notes.md
mkdir -p "$out"
rm -f "$archive" "$out/appcast.xml" "$notes"
ditto -c -k --sequesterRsrc --keepParent "$app" "$archive"
"$tools/generate_appcast" "$@" --download-url-prefix "$releases/download/$tag/" --link "$releases/tag/$tag" "$out"
# With another key generate_appcast only warns and leaves the update unsigned, which Sparkle would refuse.
if ! grep -q 'sparkle:edSignature=' "$out/appcast.xml"; then
  rm -f "$out/appcast.xml"
  fail "The key does not match SUPublicEDKey of the app, see cmake/SparklePublicKey.txt."
fi

size=$(stat -f %z "$archive" | awk '{ printf "%.1f", $1 / 1048576 }')
sed -e "s|{{TAG}}|$tag|g" -e "s|{{SIZE}}|$size|g" "$root/.github/RELEASE_TEMPLATE.md" >"$notes"
! grep '{{' "$notes" >&2 || fail "The script does not know these fields of .github/RELEASE_TEMPLATE.md."

printf '%s\n%s\n%s\n' "$archive" "$out/appcast.xml" "$notes"
# --target keeps the tag at the commit of the build, and GitHub refuses it when the commit is not pushed.
printf 'Publish them with: gh release create %s --target %s --title "OpenHotline %s" --notes-file "%s" "%s" "%s"\n' \
  "$tag" "$commit" "$tag" "$notes" "$archive" "$out/appcast.xml"
