#!/usr/bin/env python3
"""Check that the macOS app updates itself, with a release that only this Mac serves.

Copies the built app, packs a newer version of it with scripts/make_release.sh and lets Sparkle in the older copy find it.
Run it after an update of Sparkle, and after a change of the signature, of src/macos/Updates.mm or of the release script:

    scripts/check_update.py             # about 20 seconds, the game opens twice in the background
    scripts/check_update.py --by-hand   # opens the older copy, and you press the buttons of Sparkle yourself

The first way installs the update without a window, when the game quits. A second copy gets an archive with one changed byte
under the same signature, and has to stay as it is. The copies have their own identifiers, so the settings of Sparkle in the
real game stay as they are. The check needs no key of a release. The exit code is 0 if everything is right.
"""

import argparse
import datetime
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tempfile
from threading import Thread
import time

REPOSITORY = Path(__file__).resolve().parent.parent
BUILD = REPOSITORY / "cmake-build-release-arm64-apple"
IDENTIFIER = "org.openhotline.update-check"
NEW_VERSION = "99.0.0"
# A pair for tests only. Releases are signed with the key in the keychain.
TEST_KEY = "9yM4+S96Izl/eT2JPSiZHxMNGd6qrKmeC34hng3i6S4="
TEST_PUBLIC_KEY = "EmAAFV66qzL+rgsvwwTycLxIhEcfdnC0X++ZguGszlY="
# Keeps the game behind the other apps, see AGENTS.md.
IN_BACKGROUND = {"SDL_MAC_BACKGROUND_APP": "1", "SDL_WINDOW_ACTIVATE_WHEN_SHOWN": "0", "SDL_WINDOW_ACTIVATE_WHEN_RAISED": "0"}


class Handler(SimpleHTTPRequestHandler):
    """Serves the release and remembers which archives it has sent."""

    sent = set()

    def do_GET(self):
        super().do_GET()
        if self.path.endswith(".dmg"):
            self.sent.add(self.path)

    def log_message(self, *_):
        pass


def wait_for(condition, seconds):
    end = time.monotonic() + seconds
    while not condition():
        if time.monotonic() > end:
            return False
        time.sleep(0.2)
    return True


def version(app):
    # The installer replaces the bundle, so for a moment there is none.
    try:
        return plistlib.loads((app / "Contents/Info.plist").read_bytes())["CFBundleVersion"]
    except FileNotFoundError:
        return None


def copy_app(target, name, releases, new_version=None):
    """Copy the built app with a feed, a key and an identifier for the check."""
    target.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cp", "-cR", BUILD / "OpenHotline.app", target], check=True)
    plist = target / "Contents/Info.plist"
    values = plistlib.loads(plist.read_bytes())
    values |= {"CFBundleIdentifier": f"{IDENTIFIER}.{name}", "SUFeedURL": f"{releases}/latest/download/appcast.xml", "SUPublicEDKey": TEST_PUBLIC_KEY}
    if new_version:
        values |= {"CFBundleVersion": new_version, "CFBundleShortVersionString": new_version}
    plist.write_bytes(plistlib.dumps(values))
    subprocess.run(["codesign", "--force", "--sign", "-", target], check=True, capture_output=True)
    return target


def publish(work, name, releases):
    """Make a release of the new version and lay its files out as GitHub does."""
    build = work / "builds" / name
    copy_app(build / "OpenHotline.app", name, releases, NEW_VERSION)
    (build / "_deps").mkdir()
    (build / "_deps/sparkle-src").symlink_to(BUILD / "_deps/sparkle-src")
    key = build / "key"
    key.write_text(TEST_KEY)
    subprocess.run([REPOSITORY / "scripts/make_release.sh", build], check=True, stdout=subprocess.DEVNULL,
                   env=dict(os.environ, OPENHOTLINE_SPARKLE_KEY=str(key), OPENHOTLINE_DMG_NO_FINDER="1"))
    site = work / "site" / name
    for file, folder in {"appcast.xml": "latest/download", "OpenHotline-macOS.dmg": f"download/v{NEW_VERSION}"}.items():
        (site / folder).mkdir(parents=True)
        shutil.move(build / "release" / file, site / folder / file)


def publish_changed(work, name, original, address):
    """Repeat a release under another address, with one byte of the archive changed and the signature as it was."""
    site = work / "site" / name
    subprocess.run(["cp", "-cR", work / "site" / original, site], check=True)
    appcast = site / "latest/download/appcast.xml"
    appcast.write_text(appcast.read_text().replace(f"{address}/{original}/", f"{address}/{name}/"))
    archive = site / f"download/v{NEW_VERSION}/OpenHotline-macOS.dmg"
    with open(archive, "r+b") as file:
        file.seek(archive.stat().st_size // 2)
        byte = file.read(1)
        file.seek(-1, os.SEEK_CUR)
        file.write(bytes([byte[0] ^ 1]))


def set_defaults(name, **values):
    """Set what the player would have answered. The last check is long ago, so the next one comes at once."""
    values |= {"SUEnableAutomaticChecks": True, "SULastCheckTime": datetime.datetime(2020, 1, 1)}
    subprocess.run(["defaults", "import", f"{IDENTIFIER}.{name}", "-"], input=plistlib.dumps(values), check=True)


def clean_up(names):
    for name in names:
        subprocess.run(["defaults", "delete", f"{IDENTIFIER}.{name}"], capture_output=True)
        # macOS keeps the file of deleted defaults, without anything in it.
        (Path.home() / "Library/Preferences" / f"{IDENTIFIER}.{name}.plist").unlink(missing_ok=True)
        for folder in ("Caches", "HTTPStorages"):
            shutil.rmtree(Path.home() / "Library" / folder / f"{IDENTIFIER}.{name}", ignore_errors=True)


def check_by_itself(work, address):
    names = ["signed", "changed"]
    apps = {}
    games = []
    try:
        publish(work, "signed", f"{address}/signed")
        publish_changed(work, "changed", "signed", address)
        for name in names:
            apps[name] = copy_app(work / "installed" / name / "OpenHotline.app", name, f"{address}/{name}")
            set_defaults(name, SUAutomaticallyUpdate=True)
        old_version = version(apps["signed"])
        for app in apps.values():
            games.append(subprocess.Popen([app / "Contents/MacOS/OpenHotline", "--window", "--no-sound"], env=os.environ | IN_BACKGROUND,
                                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
        if not wait_for(lambda: len(Handler.sent) == len(names), 30):
            return ["Sparkle has not fetched both archives"]
        # Sparkle unpacks and checks an archive in about two seconds. It installs the update after the game has quit.
        time.sleep(6)
        for game in games:
            game.terminate()
            game.wait(10)
        problems = []
        if not wait_for(lambda: version(apps["signed"]) == NEW_VERSION, 15):
            problems.append(f"The signed update is not installed: the app still has version {version(apps['signed'])}")
        elif subprocess.run(["codesign", "--verify", "--deep", "--strict", apps["signed"]], capture_output=True).returncode:
            problems.append("The signature of the updated app is broken")
        if version(apps["changed"]) != old_version:
            problems.append("Sparkle has installed an archive that does not match its signature")
        return problems
    finally:
        for game in games:
            game.kill()
        clean_up(names)


def check_by_hand(work, address):
    try:
        publish(work, "by-hand", f"{address}/by-hand")
        app = copy_app(work / "installed/OpenHotline.app", "by-hand", f"{address}/by-hand")
        set_defaults("by-hand")
        print(f"The game opens with version {version(app)} and should offer {NEW_VERSION}. Press Install Update, then Install and Relaunch.")
        subprocess.run(["open", "-n", "-a", app, "--args", "--window"], check=True)
        input("Press Return here when you have finished. ")
        subprocess.run(["pkill", "-f", f"{app}/Contents/MacOS/OpenHotline"])
        installed = wait_for(lambda: version(app) == NEW_VERSION, 5)
        return [] if installed else [f"The app still has version {version(app)}"]
    finally:
        clean_up(["by-hand"])


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--by-hand", action="store_true", help="press the buttons of Sparkle yourself")
    options = parser.parse_args()
    if not (BUILD / "OpenHotline.app").is_dir():
        sys.exit("Build the game first: ./scripts/build.sh release-arm64-apple")
    with tempfile.TemporaryDirectory() as folder:
        # Sparkle compares paths, and /var is a link.
        work = Path(folder).resolve()
        (work / "site").mkdir()
        server = ThreadingHTTPServer(("127.0.0.1", 0), partial(Handler, directory=work / "site"))
        Thread(target=server.serve_forever, daemon=True).start()
        address = f"http://127.0.0.1:{server.server_port}"
        problems = (check_by_hand if options.by_hand else check_by_itself)(work, address)
    for problem in problems:
        print(problem, file=sys.stderr)
    if problems:
        sys.exit(1)
    print(f"OK: the app has updated itself to {NEW_VERSION}" + ("" if options.by_hand else " and has refused a changed archive"))


if __name__ == "__main__":
    main()
