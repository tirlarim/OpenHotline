"""Check scripts/make_release.sh on a small app with a key of its own.

Usage: make_release_test.py <sparkle-release-archive-directory>
"""

import os
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ElementTree

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))
from check_update import TEST_KEY, TEST_PUBLIC_KEY

SCRIPT = Path(__file__).resolve().parent.parent / "scripts" / "make_release.sh"
SPARKLE = Path(sys.argv.pop(1)) if len(sys.argv) > 1 else None
OTHER_KEY = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA="
RELEASES = "https://example.com/owner/repo/releases"
SPARKLE_NAMESPACE = "{http://www.andymatuschak.org/xml-namespaces/sparkle}"


@unittest.skipUnless(SPARKLE, "Pass the directory of the Sparkle release archive")
class MakeReleaseTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.build = Path(temporary.name)
        (self.build / "_deps").mkdir()
        (self.build / "_deps" / "sparkle-src").symlink_to(SPARKLE)
        self.app = self.build / "OpenHotline.app"
        self.write_app(feed=f"{RELEASES}/latest/download/appcast.xml")

    def write_app(self, feed):
        contents = self.app / "Contents"
        (contents / "MacOS").mkdir(parents=True, exist_ok=True)
        shutil.copy("/usr/bin/true", contents / "MacOS" / "OpenHotline")
        with open(contents / "Info.plist", "wb") as file:
            plistlib.dump({
                "CFBundleExecutable": "OpenHotline",
                "CFBundleIdentifier": "org.openhotline.app",
                "CFBundleName": "OpenHotline",
                "CFBundlePackageType": "APPL",
                "CFBundleShortVersionString": "1.2.3",
                "CFBundleVersion": "1.2.3",
                "SUFeedURL": feed,
                "SUPublicEDKey": TEST_PUBLIC_KEY,
            }, file)
        subprocess.run(["codesign", "--force", "--sign", "-", self.app], check=True, capture_output=True)

    def release(self, key=TEST_KEY):
        key_file = self.build / "key"
        key_file.write_text(key)
        environment = dict(os.environ, OPENHOTLINE_SPARKLE_KEY=str(key_file))
        return subprocess.run([SCRIPT, self.build], env=environment, capture_output=True, text=True)

    def test_names_the_signed_archive_of_the_release(self):
        result = self.release()
        self.assertEqual(result.returncode, 0, result.stderr)
        archive = self.build / "release" / "OpenHotline-macOS.zip"
        item = ElementTree.parse(self.build / "release" / "appcast.xml").find("channel/item")
        enclosure = item.find("enclosure")
        self.assertEqual(enclosure.get("url"), f"{RELEASES}/download/v1.2.3/OpenHotline-macOS.zip")
        self.assertEqual(int(enclosure.get("length")), archive.stat().st_size)
        self.assertTrue(enclosure.get(SPARKLE_NAMESPACE + "edSignature"))
        self.assertEqual(item.findtext(SPARKLE_NAMESPACE + "version"), "1.2.3")
        self.assertEqual(item.findtext("link"), f"{RELEASES}/tag/v1.2.3")
        self.assertIn("gh release create v1.2.3", result.stdout)

    def test_fills_in_the_text_of_the_release(self):
        result = self.release()
        self.assertEqual(result.returncode, 0, result.stderr)
        notes = self.build / "release" / "notes.md"
        text = notes.read_text()
        commit = subprocess.run(["git", "rev-parse", "HEAD"], cwd=SCRIPT.parent, check=True, capture_output=True, text=True).stdout.strip()
        self.assertNotIn("{{", text)
        self.assertIn("/releases/download/v1.2.3/OpenHotline-macOS.zip", text)
        icon = re.search(r"/raw/v1\.2\.3/([^\"]+)", text)
        self.assertTrue(icon and (SCRIPT.parent.parent / icon[1]).is_file(), "The icon of the release is not in the repository")
        self.assertIn(f'--target {commit} --title "OpenHotline v1.2.3" --notes-file "{notes}"', result.stdout)

    def test_keeps_the_signature_of_the_app(self):
        self.assertEqual(self.release().returncode, 0)
        unpacked = self.build / "unpacked"
        subprocess.run(["ditto", "-x", "-k", self.build / "release" / "OpenHotline-macOS.zip", unpacked], check=True)
        subprocess.run(["codesign", "--verify", "--deep", "--strict", unpacked / "OpenHotline.app"], check=True, capture_output=True)

    def test_stops_without_a_feed(self):
        self.write_app(feed="")
        result = self.release()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("OPENHOTLINE_RELEASES", result.stderr)

    def test_stops_with_another_key(self):
        result = self.release(OTHER_KEY)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("SUPublicEDKey", result.stderr)
        self.assertFalse((self.build / "release" / "appcast.xml").exists())

    def test_stops_with_a_broken_signature(self):
        (self.app / "Contents" / "MacOS" / "OpenHotline").write_bytes(b"changed")
        result = self.release()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("signature", result.stderr)


if __name__ == "__main__":
    unittest.main()
