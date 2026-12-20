#!/usr/bin/env python3
"""Input validation regression tests; no game data or network required."""
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import zipfile

SPEC = importlib.util.spec_from_file_location(
    "bootstrap_assets", Path(__file__).resolve().parents[1] / "scripts/bootstrap-assets.py"
)
assets = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(assets)


class AssetTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name) / "path with spaces"
        self.root.mkdir()
        self.apk = self.root / "source.apk"
        self.pin = self.root / "game.json"
        self.layout = self.root / "layout-template.txt"
        self.out = self.root / "generated"
        self.libraries = {name: name.encode() for name in (
            "libc++_shared.so", "libNimble.so", "libPVZ2.so", "libRFLib.so")}
        with zipfile.ZipFile(self.apk, "w") as archive:
            for name, data in self.libraries.items():
                archive.writestr("lib/arm64-v8a/" + name, data)
        self.pin.write_text(json.dumps({"libs_sha256": {
            name: hashlib.sha256(data).hexdigest() for name, data in self.libraries.items()
        }}), encoding="utf-8")
        self.layout.write_text("# Relative library paths\n" + "".join(
            f"{name} 0x{(index + 1) * 0x10000:x}\n"
            for index, name in enumerate(self.libraries)), encoding="utf-8")

    def prepare(self):
        return assets.prepare(self.apk, self.pin, self.layout, self.out)

    def test_valid_input_is_repeatable_and_does_not_modify_apk(self):
        before = self.apk.read_bytes()
        first = self.prepare()
        layout = (self.out / "layout.txt").read_bytes()
        self.assertEqual(first, self.prepare())
        self.assertEqual(layout, (self.out / "layout.txt").read_bytes())
        self.assertEqual(before, self.apk.read_bytes())
        for name, data in self.libraries.items():
            self.assertEqual(data, (self.out / name).read_bytes())

    def test_corrupt_library_publishes_nothing(self):
        pin = json.loads(self.pin.read_text())
        pin["libs_sha256"]["libRFLib.so"] = "0" * 64
        self.pin.write_text(json.dumps(pin))
        with self.assertRaisesRegex(ValueError, "libRFLib.so: SHA256"):
            self.prepare()
        self.assertFalse(self.out.exists())

    def test_missing_library_publishes_nothing(self):
        with zipfile.ZipFile(self.apk, "w") as archive:
            archive.writestr("not-the-required-library", b"x")
        with self.assertRaises(KeyError):
            self.prepare()
        self.assertFalse(self.out.exists())

    def test_duplicate_layout_does_not_replace_previous_good_output(self):
        self.prepare()
        before = (self.out / "layout.txt").read_bytes()
        self.layout.write_text("libPVZ2.so 0x10000\n" * 4)
        with self.assertRaisesRegex(ValueError, "exactly once"):
            self.prepare()
        self.assertEqual(before, (self.out / "layout.txt").read_bytes())


if __name__ == "__main__":
    unittest.main()
