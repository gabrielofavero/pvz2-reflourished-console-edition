#!/usr/bin/env python3
"""Validate pinned Android libraries and prepare the per-machine guest layout.

Reads the APK directly; neither the APK nor player data is modified.
"""
import argparse
import hashlib
import json
from pathlib import Path
import os
import tempfile
import zipfile


def atomic_write(path, data):
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
            temporary = Path(stream.name)
            stream.write(data)
        os.replace(temporary, path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


def prepare(apk, game_pin, layout_template, destination):
    game = json.loads(Path(game_pin).read_text(encoding="utf-8"))
    destination = Path(destination)
    with zipfile.ZipFile(apk) as archive:
        # Verify the entire set before publishing even one library.
        libraries = {}
        for name, expected in game["libs_sha256"].items():
            data = archive.read("lib/arm64-v8a/" + name)
            actual = hashlib.sha256(data).hexdigest()
            if actual != expected:
                raise ValueError(f"{name}: SHA256 {actual}, expected {expected}; use the pinned Darwin release's APK")
            libraries[name] = data
    template = Path(layout_template).read_text(encoding="utf-8")
    layout = []
    for line in template.splitlines():
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        name, base = line.rsplit(None, 1)
        if name not in libraries:
            raise ValueError(f"Unknown layout library: {name}")
        int(base, 16)
        layout.append(f"{name} {base}\n")
    if len(layout) != len(libraries) or len({line.split()[0] for line in layout}) != len(libraries):
        raise ValueError("The layout must contain all four pinned libraries exactly once")
    destination.mkdir(parents=True, exist_ok=True)
    for name, data in libraries.items():
        atomic_write(destination / name, data)
    atomic_write(destination / "layout.txt", "".join(layout).encode("ascii"))
    return {name: hashlib.sha256(data).hexdigest() for name, data in libraries.items()}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apk", required=True, type=Path)
    parser.add_argument("--game-pin", required=True, type=Path)
    parser.add_argument("--layout-template", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    hashes = prepare(args.apk, args.game_pin, args.layout_template, args.out)
    print(json.dumps({"libraries": hashes, "layout": str(args.out / "layout.txt")}, indent=2))
