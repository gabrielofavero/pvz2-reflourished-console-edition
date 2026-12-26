"""Inventory compact switch-shaped branches that discovery cannot resolve.

Unresolved sites are review candidates, not proof of a missing runtime target.
Use --require-resolved for a strict preflight gate after reviewing the inventory.
"""
# SPDX-License-Identifier: GPL-2.0-only
import argparse
import json
from pathlib import Path
import re
import runpy
import struct


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("symbols", type=Path)
    parser.add_argument("layout", type=Path)
    parser.add_argument("--out", type=Path)
    parser.add_argument("--require-resolved", action="store_true")
    args = parser.parse_args()
    scanner = runpy.run_path(str(Path(__file__).with_name("elf-image.py")))
    symbols = json.loads(args.symbols.read_text(encoding="utf-8"))
    image = args.image.read_bytes()
    base = symbols["image_base"]
    ranges, modules = [], []
    for line in args.layout.read_text(encoding="utf-8-sig").splitlines():
        match = re.fullmatch(r"\s*([^#].*?)\s+(0x[0-9a-fA-F]+)\s*", line)
        if not match:
            continue
        path, address = Path(match[1]), int(match[2], 16)
        if not path.is_absolute():
            path = args.layout.parent / path
        elf = scanner["Elf"](path.read_bytes(), str(path))
        for ph in elf.phdrs:
            if ph["type"] == 1 and ph["flags"] & 1 and ph["filesz"]:
                lo, hi = address + ph["vaddr"], address + ph["vaddr"] + ph["filesz"]
                if not 0 <= lo-base <= hi-base <= len(image):
                    raise ValueError(f"{path}: code lies outside the supplied image")
                ranges.append((lo, hi))
                modules.append((path.name, address, lo, hi))
    tables = scanner["relative_jump_tables"](image, base, ranges)
    branches = re.compile(rb"[\x00\x20\x40\x60\x80\xa0\xc0\xe0][\x00-\x03]\x1f\xd6")
    candidates, unresolved = 0, []
    for name, module_base, lo, hi in modules:
        for match in branches.finditer(image, lo-base+24, hi-base):
            pos = match.start()
            if pos & 3:
                continue
            words = struct.unpack_from("<7I", image, pos-24)
            if not any(word & 0xffe0fc00 in (0x8b208800, 0x8b20a800, 0x8b000800, 0x8b204800)
                       for word in words[-5:-1]):
                continue
            if not any(word & 0x9f000000 == 0x10000000 for word in words[:-1]):
                continue
            candidates += 1
            if base+pos not in tables:
                unresolved.append({"library": name, "offset": f"0x{base+pos-module_base:x}",
                                   "pc": f"0x{base+pos:x}"})
    report = {"candidate_sites": candidates, "resolved_tables": len(tables),
              "unresolved_count": len(unresolved), "unresolved": unresolved}
    if args.out:
        args.out.write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")
    print(f"Compact switch preflight: {candidates} candidates; {len(unresolved)} unresolved review sites.")
    for site in unresolved[:10]:
        print(f"  {site['library']}+{site['offset']}")
    return int(args.require_resolved and bool(unresolved))


if __name__ == "__main__":
    raise SystemExit(main())
