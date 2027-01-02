"""Check that a translated Xbox guest has dispatch code for every build seed."""
# SPDX-License-Identifier: GPL-2.0-only
import argparse
import ctypes
import json
from pathlib import Path


class Descriptor(ctypes.Structure):
    _fields_ = [
        ("abi", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
        ("count", ctypes.c_uint64),
        ("addresses", ctypes.POINTER(ctypes.c_uint64)),
        ("functions", ctypes.POINTER(ctypes.c_void_p)),
    ]


def format_pc(pc, libraries):
    for name, library in libraries.items():
        offset = pc - library["base"]
        if 0 <= offset < library["span"]:
            return f"{name}+0x{offset:x} (0x{pc:x})"
    return f"0x{pc:x}"


def verify(image, symbols, entries):
    module = ctypes.CDLL(str(image.resolve(strict=True)))
    describe = module.snx_lib_module
    describe.restype = ctypes.POINTER(Descriptor)
    descriptor = describe().contents
    max_entries = symbols["image_span"] // 4 + symbols["stub_count"] * 2
    if descriptor.abi != 18 or not 0 < descriptor.count <= max_entries:
        raise ValueError(f"unexpected AOT descriptor ABI {descriptor.abi} or size {descriptor.count}")
    if not descriptor.addresses or not descriptor.functions:
        raise ValueError("AOT descriptor has no dispatch arrays")

    missing = set(entries)
    for index in range(descriptor.count):
        pc = descriptor.addresses[index]
        if pc in missing and descriptor.functions[index]:
            missing.remove(pc)
    if missing:
        libraries = symbols["libraries"]
        for pc in sorted(missing)[:20]:
            sites = [format_pc(int(site, 16), libraries) for site, targets in symbols["jump_tables"].items()
                     if pc in targets]
            source = " from switch " + ", ".join(sites) if sites else ""
            print(f"Missing dispatch entry {format_pc(pc, libraries)}{source}")
        print(f"AOT coverage failed. {len(missing)} of {len(entries)} required entries are missing.")
        return 1

    print(f"AOT coverage verified for {len(entries)} required entries, including "
          f"{len(symbols['jump_targets'])} targets from {len(symbols['jump_tables'])} jump tables.")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("symbols", type=Path)
    parser.add_argument("entries", type=Path)
    args = parser.parse_args()
    try:
        symbols = json.loads(args.symbols.read_text(encoding="utf-8"))
        entries = {int(line, 16) for line in args.entries.read_text(encoding="ascii").splitlines() if line.strip()}
        if not entries:
            raise ValueError("no required entries were supplied")
        return verify(args.image, symbols, entries)
    except (AttributeError, OSError, ValueError) as error:
        parser.exit(1, f"AOT coverage verification failed: {error}\n")


if __name__ == "__main__":
    raise SystemExit(main())
