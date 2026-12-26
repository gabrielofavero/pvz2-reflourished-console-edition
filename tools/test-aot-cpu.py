"""Translate a vector guest and reject AVX/BMI instructions in its distributed image."""
# SPDX-License-Identifier: GPL-2.0-only
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--snxtl", required=True, type=Path)
    parser.add_argument("--clang", required=True, type=Path)
    parser.add_argument("--objdump", required=True, type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    scratch_root = root / "out" / "bootstrap"
    scratch_root.mkdir(parents=True, exist_ok=True)
    for location in (scratch_root, args.snxtl.parent, Path(tempfile.gettempdir())):
        if shutil.disk_usage(location).free < 64 * 1024 * 1024:
            raise RuntimeError(f"Need 64 MB free for the CPU regression check: {location}")
    env = dict(os.environ)
    env["PATH"] = str(args.clang.parent) + os.pathsep + env["PATH"]

    def run(*command):
        result = subprocess.run([str(x) for x in command], env=env,
                                capture_output=True, text=True)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)
        return result.stdout

    with tempfile.TemporaryDirectory(prefix="aot-cpu-", dir=scratch_root) as directory:
        scratch = Path(directory)
        source = scratch / "vector.c"
        source.write_text("""
typedef unsigned long long vector128 __attribute__((vector_size(16)));
volatile vector128 slot;
void broadcast(unsigned long long value) {
    vector128 lanes = {value, value};
    slot = lanes;
}
unsigned long long sum(void) {
    vector128 lanes = slot;
    return lanes[0] + lanes[1];
}
""", encoding="ascii")
        guest = scratch / "vector.so"
        run(args.clang, "--target=aarch64-linux-android", "-fuse-ld=lld",
            "-nostdlib", "-shared", "-fPIC", "-O2", source, "-o", guest)
        layout = scratch / "layout.txt"
        layout.write_text("vector.so 0x10000000\n", encoding="ascii")
        image = scratch / "vector.dll"
        run(args.snxtl, "--layout", layout, "--cache", scratch / "cache", "--out", image)
        assembly = run(args.objdump, "-d", "--no-show-raw-insn", image)
        instructions = re.findall(r"^\s*[0-9a-f]+:\s+(\S+)", assembly, re.MULTILINE)
        if not instructions:
            raise RuntimeError("No instructions disassembled")
        bmi = {"andn", "bextr", "blsi", "blsmsk", "blsr", "bzhi", "mulx",
               "pdep", "pext", "rorx", "sarx", "shlx", "shrx", "lzcnt", "tzcnt"}
        forbidden = {op for op in instructions if
                     (op.startswith("v") and op not in {"verr", "verw"}) or
                     op.rstrip("qlwb") in bmi}
        if forbidden:
            raise RuntimeError("Build-PC CPU instructions in AOT image: " + ", ".join(sorted(forbidden)))
        print(f"PASS: vector guest and runtime helpers contain no AVX/BMI instructions "
              f"({len(instructions)} instructions inspected).")


if __name__ == "__main__":
    main()
