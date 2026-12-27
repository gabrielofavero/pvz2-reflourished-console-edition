#!/usr/bin/env python3
"""elf-image -- the guest's memory image, built at translation time.

    elf-image.py <layout> <out.img> [--stubs <count|auto>] [--stubs-out <file>]
                 [--symbols-out <file> --want name[,name...]] [--imports-out <file>]
                 [--weak-host name[,name...]]

The layout is snxtl's: one library per line, `<path> <base in hex>`, paths relative to the
layout file, in load order. Translated code holds guest addresses as absolute constants, so
an image is only valid for the layout it was built at. This tool builds the other half of
that layout: the bytes the guest's address space holds, ready to be placed in one flat
allocation and handed to the CPU as `mem` (cpu.h: "the host address of guest address 0"; a
translated access is mem + guest address).

What it does, in the order the runtime's loader does it:

  * every PT_LOAD segment of every library is copied to its own virtual address, file bytes
    first, .bss left zero (the buffer starts zeroed, and the memsz/filez difference is
    already inside the segment);
  * the dynamic relocations are applied -- R_AARCH64_RELATIVE, _GLOB_DAT, _JUMP_SLOT,
    _ABS64 and RELR. A symbol one library defines for another resolves through the layout's
    own symbol table, first definition wins in load order;
  * an unresolved weak symbol is zero unless another library requires it as a host import
    or --weak-host lists an available implementation;
  * the remaining imports are host calls. With --stubs, each distinct one
    gets a numbered guest stub (`svc #i; ret`, the same page snxtl translates) and every
    patch site points there; the manifest written by --stubs-out says which symbol is which
    number, so the host's svc handler knows what it is being asked for. The stub page sits
    above every library, at a 64 KiB boundary -- snxtl must be given the same base.

So the console copies bytes and installs handlers; everything the build could know is
already applied, and a relocation the tool cannot type is a build error instead of a fault
on the console.

Symbols: the addresses the app calls are written to a small JSON with --symbols-out, so the
build script can generate a header from them -- no second ELF reader in PowerShell.

The image is byte-for-byte what the guest would see: byte i of the file is guest address
image_base + i, so the host places that byte at host address mem + image_base + i, which is
why the app sets mem = arena - image_base.
"""
import json
import hashlib
import os
import struct
import sys

PT_LOAD = 1
SHT_RELA = 4
SHT_REL = 9
SHT_RELR = 19
SHT_DYNSYM = 11
SHT_INIT_ARRAY = 14
PT_DYNAMIC = 2
DT_INIT = 12
STT_OBJECT = 1
STT_FUNC = 2
STT_TLS = 6
STB_WEAK = 2
EM_AARCH64 = 183
PAGE = 4096
STUB_ALIGN = 0x10000

R_AARCH64_NONE = 0
R_AARCH64_ABS64 = 257
R_AARCH64_GLOB_DAT = 1025
R_AARCH64_JUMP_SLOT = 1026
R_AARCH64_RELATIVE = 1027

RELOC_NAMES = {
    R_AARCH64_NONE: "NONE",
    R_AARCH64_ABS64: "ABS64",
    R_AARCH64_GLOB_DAT: "GLOB_DAT",
    R_AARCH64_JUMP_SLOT: "JUMP_SLOT",
    R_AARCH64_RELATIVE: "RELATIVE",
}


def die(msg):
    sys.stderr.write("elf-image: %s\n" % msg)
    raise SystemExit(2)


class Elf:
    def __init__(self, data, path):
        self.data = data
        self.path = path
        if len(data) < 64 or data[:4] != b"\x7fELF":
            die("%s is not an ELF file" % path)
        if data[4] != 2 or data[5] != 1:
            die("%s is not a 64-bit little-endian ELF" % path)
        (self.e_type, self.e_machine, self.e_version, self.e_entry, self.e_phoff,
         self.e_shoff, self.e_flags, self.e_ehsize, self.e_phentsize, self.e_phnum,
         self.e_shentsize, self.e_shnum, self.e_shstrndx) = struct.unpack_from(
            "<HHIQQQIHHHHHH", data, 16)
        if self.e_machine != EM_AARCH64:
            die("%s is not AArch64 (machine %d)" % (path, self.e_machine))
        self.phdrs = []
        for i in range(self.e_phnum):
            off = self.e_phoff + i * self.e_phentsize
            p = struct.unpack_from("<IIQQQQQQ", data, off)
            self.phdrs.append({
                "type": p[0], "flags": p[1], "offset": p[2], "vaddr": p[3],
                "filesz": p[5], "memsz": p[6], "align": p[7]})
        self.shdrs = []
        for i in range(self.e_shnum):
            off = self.e_shoff + i * self.e_shentsize
            s = struct.unpack_from("<IIQQQQIIQQ", data, off)
            self.shdrs.append({
                "name": s[0], "type": s[1], "addr": s[3], "offset": s[4],
                "size": s[5], "link": s[6], "info": s[7], "entsize": s[9]})


def dynsym(elf):
    """Every .dynsym entry, in symbol-number order, with its name resolved."""
    out = []
    for sh in elf.shdrs:
        if sh["type"] != SHT_DYNSYM or sh["entsize"] < 24:
            continue
        strtab = elf.shdrs[sh["link"]]
        for i in range(sh["size"] // sh["entsize"]):
            off = sh["offset"] + i * sh["entsize"]
            st_name, st_info, st_other, st_shndx, st_value, st_size = struct.unpack_from(
                "<IBBHQQ", elf.data, off)
            name = ""
            if st_name:
                end = elf.data.index(b"\0", strtab["offset"] + st_name)
                name = elf.data[strtab["offset"] + st_name:end].decode("utf-8", "replace")
            out.append({"name": name, "kind": st_info & 0xF, "binding": st_info >> 4,
                        "defined": st_shndx != 0,
                        "value": st_value, "size": st_size})
        return out
    return out


def layout_entries(path):
    """The layout's (library path, base) pairs; paths relative to the layout file."""
    folder = os.path.dirname(os.path.abspath(path))
    libs = []
    try:
        with open(path, "r", encoding="utf-8-sig") as f:
            lines = f.readlines()
    except OSError as e:
        die("cannot read the layout %s: %s" % (path, e))
    for line in lines:
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        # the base is the last token and the path everything before it, so a checkout
        # whose folder has a space in it still works
        p, _, base_s = line.rpartition(" ")
        if not p:
            p, _, base_s = line.rpartition("\t")
        if not p:
            die("bad layout line: %s" % line)
        try:
            base = int(base_s.strip(), 16)
        except ValueError:
            die("bad base %r in the layout line: %s" % (base_s, line))
        if base & (PAGE - 1):
            die("base 0x%x of %s is not page-aligned" % (base, p))
        p = p.strip()
        libs.append((p if os.path.isabs(p) else os.path.join(folder, p), base))
    if not libs:
        die("the layout names no libraries")
    return libs


def build_image(libs):
    """One flat buffer holding every library at its own address, and the common base."""
    image_base = min(l["base"] for l in libs)
    for l in libs:
        span = 0
        segments = 0
        for ph in l["elf"].phdrs:
            if ph["type"] != PT_LOAD or ph["memsz"] == 0:
                continue
            span = max(span, ph["vaddr"] + ph["memsz"])
            segments += 1
        if not segments:
            die("%s has no loadable segments" % l["path"])
        l["span"] = (span + PAGE - 1) & ~(PAGE - 1)
        l["image_offset"] = l["base"] - image_base
        l["segments"] = segments
        l["symbols"] = dynsym(l["elf"])

    span = max(l["image_offset"] + l["span"] for l in libs)
    image = bytearray(span)
    for l in libs:
        elf = l["elf"]
        for ph in elf.phdrs:
            if ph["type"] != PT_LOAD or ph["memsz"] == 0:
                continue
            if ph["offset"] + ph["filesz"] > len(elf.data):
                die("%s: segment at 0x%x runs past the file" % (l["path"], ph["vaddr"]))
            at = l["image_offset"] + ph["vaddr"]
            image[at:at + ph["filesz"]] = elf.data[ph["offset"]:ph["offset"] + ph["filesz"]]
    return image, image_base


def patch(image, offset, value, what):
    if offset & 7 or offset + 8 > len(image):
        die("%s: relocation write at 0x%x is outside the image or misaligned" % (what, offset))
    struct.pack_into("<Q", image, offset, value & 0xFFFFFFFFFFFFFFFF)


def constructors(lib, image):
    elf = lib["elf"]
    for ph in elf.phdrs:
        if ph["type"] != PT_DYNAMIC:
            continue
        for offset in range(ph["offset"], ph["offset"] + ph["filesz"], 16):
            tag, value = struct.unpack_from("<qQ", elf.data, offset)
            if tag == 0:
                break
            if tag == DT_INIT and value:
                yield lib["base"] + value
    for sh in elf.shdrs:
        if sh["type"] != SHT_INIT_ARRAY:
            continue
        at = lib["image_offset"] + sh["addr"]
        if sh["size"] % 8 or at + sh["size"] > lib["image_offset"] + lib["span"]:
            die("%s: invalid constructor array" % lib["path"])
        for offset in range(at, at + sh["size"], 8):
            value, = struct.unpack_from("<Q", image, offset)
            if value not in (0, (1 << 64) - 1):
                yield value


def stub_page(base, count):
    """`svc #i; ret` for i in 0..count-1: the same bytes snxtl translates, and what the
    guest's own memory holds at those addresses in the runtime."""
    out = bytearray(count * 8)
    for i in range(count):
        struct.pack_into("<II", out, i * 8, 0xD4000001 | (i << 5), 0xD65F03C0)
    return out


def apply_relocations(lib, image, defined, host_symbols, imports, relocated):
    """Applies one library's relocations at its place in the image.

    `defined` maps guest symbols to addresses. Relocations for host imports go to `imports`.
    An unresolved weak symbol without a host implementation keeps its ELF null value."""
    elf = lib["elf"]
    base = lib["base"]
    shift = lib["image_offset"]
    counts = {}

    def field_addend(at):
        return struct.unpack_from("<q", image, at)[0]

    def write(at, address):
        patch(image, at, address, elf.path)
        if relocated is not None:
            relocated.add(address & ((1 << 64) - 1))

    def one(sh, entry):
        r_offset, r_info = struct.unpack_from("<QQ", elf.data, entry)
        r_type = r_info & 0xFFFFFFFF
        r_sym = r_info >> 32
        at = shift + r_offset
        if r_offset >= lib["span"]:
            return  # not part of the mapped image (debug or non-alloc sections)
        if sh["type"] == SHT_RELA:
            addend = struct.unpack_from("<q", elf.data, entry + 16)[0]
        else:
            # REL keeps the addend in the field itself (the relative forms only).
            addend = field_addend(at)
        counts[r_type] = counts.get(r_type, 0) + 1
        if r_type == R_AARCH64_NONE:
            return
        if r_type == R_AARCH64_RELATIVE:
            write(at, base + addend)
            return
        if r_type in (R_AARCH64_GLOB_DAT, R_AARCH64_JUMP_SLOT, R_AARCH64_ABS64):
            name = ""
            if r_sym:
                sym = lib["symbols"][r_sym] if r_sym < len(lib["symbols"]) else None
                if sym is None:
                    die("%s: relocation %s names symbol %d, which .dynsym does not hold"
                        % (elf.path, RELOC_NAMES.get(r_type, str(r_type)), r_sym))
                name = sym["name"]
            if not name:
                # symbol 0: the symbol's value is 0, so the addend is the answer
                write(at, addend)
            elif name in defined:
                write(at, defined[name] + addend)
            elif sym["binding"] == STB_WEAK and name not in host_symbols:
                write(at, addend)
            else:
                imports.append({"address": base + r_offset, "symbol": name,
                                "type": RELOC_NAMES[r_type]})
                patch(image, at, 0, elf.path)
            return
        die("%s: relocation type %d (%s) at 0x%x is not one this tool can resolve"
            % (elf.path, r_type, RELOC_NAMES.get(r_type, "?"), r_offset))

    for sh in elf.shdrs:
        if sh["type"] not in (SHT_RELA, SHT_REL) or not sh["entsize"]:
            continue
        for i in range(sh["size"] // sh["entsize"]):
            one(sh, sh["offset"] + i * sh["entsize"])

    # RELR (SHT_RELR): packed relative relocations, the implicit addend in the field.
    for sh in elf.shdrs:
        if sh["type"] != SHT_RELR:
            continue
        counts[R_AARCH64_RELATIVE] = counts.get(R_AARCH64_RELATIVE, 0)

        def relative(at):
            write(at, base + field_addend(at))
            counts[R_AARCH64_RELATIVE] += 1

        offset = 0
        pos, end = sh["offset"], sh["offset"] + sh["size"]
        while pos < end:
            entry = struct.unpack_from("<Q", elf.data, pos)[0]
            pos += 8
            if not (entry & 1):
                offset = entry
                relative(shift + offset)
                offset += 8
            else:
                for bit in range(63):
                    if entry & (2 << bit):
                        relative(shift + offset + bit * 8)
                offset += 63 * 8
    return counts


def aarch64_pc_delta(word):
    immediate = ((word >> 29) & 3) | (((word >> 5) & 0x7ffff) << 2)
    return immediate - 0x200000 if immediate & 0x100000 else immediate


def floating_setup_preserves_integer_state(word):
    """FP instructions that change neither general registers nor NZCV."""
    return (word & 0xffe0fc00 in (0x1e203800, 0x1e201800) or  # fsub/fdiv Sd, Sn, Sm
            word & 0xfffffc00 == 0x5e21d800 or  # scvtf Sd, Sn
            word & 0xffffffe0 == 0x1e2703e0 or  # fmov Sd, wzr
            word & 0x3fc00000 in (0x2d000000, 0x2d400000) or  # FP pair load/store, no writeback
            word & 0x3f000000 == 0x3d000000)  # FP load/store, unsigned offset


def switch_guard_bound(image, beginning, guard_pos):
    """Find a CMP whose flags and selector survive through the conditional branch."""
    setup = []
    for offset in range(guard_pos - 4, max(beginning, guard_pos - 48) - 1, -4):
        word = struct.unpack_from("<I", image, offset)[0]
        if word & 0x7fc0001f == 0x7100001f:  # cmp W/Xselector, #limit
            selector = (word >> 5) & 31
            if switch_setup_preserves(setup, (selector,)):
                return word
            break
        if word & 0x3fc00000 == 0x39000000 or word & 0x7fc00000 == 0x29000000:
            continue  # STR/STP without writeback
        if not switch_setup_preserves((word,), ()):
            break
        setup.append(word)
    return None


def compact_jump_targets(image, image_base, lo, hi, pos, forward_bounds):
    """Recognize switches with byte or halfword offsets in units of instructions."""
    def word_at(offset):
        return struct.unpack_from("<I", image, offset)[0]

    beginning = lo - image_base
    branch = word_at(pos)
    offset_add_pos = next((at for at in range(pos - 4, pos - 20, -4)
                           if word_at(at) & 0xffe0fc00 in
                           (0x8b208800, 0x8b20a800, 0x8b000800, 0x8b204800)), None)
    if offset_add_pos is None:
        return []
    suffix = struct.unpack_from(f"<{(pos - offset_add_pos) // 4 - 1}I", image, offset_add_pos + 4)
    if not switch_setup_preserves(suffix, ((branch >> 5) & 31,)):
        return []
    first, second, offset_add = struct.unpack_from("<3I", image, offset_add_pos - 8)
    anchor_before_load = first & 0x9f000000 == 0x10000000
    anchor, load = (first, second) if anchor_before_load else (second, first)
    anchor_pos = offset_add_pos - (8 if anchor_before_load else 4)
    add_opcode = offset_add & 0xffe0fc00
    signed = add_opcode in (0x8b208800, 0x8b20a800)  # SXTB/SXTH #2
    halfword = load >> 30 == 1
    # LDRB/LDRH with UXTW or a 64-bit index. The halfword index is scaled by two.
    load_opcode = load & 0xffe0fc00
    byte_loads = (0x38604800, 0x38605800, 0x38606800, 0x38607800)
    halfword_loads = (0x78605800, 0x78607800)
    offset_register = load & 31
    selector, table_register = (load >> 16) & 31, (load >> 5) & 31
    if (load_opcode not in (halfword_loads if halfword else byte_loads) or
        (signed and halfword != (add_opcode == 0x8b20a800)) or
        anchor & 0x9f000000 != 0x10000000 or  # adr Xbase, cases
        (anchor & 31) == offset_register or
        (anchor_before_load and (anchor & 31) in (selector, table_register)) or
        ((offset_add >> 16) & 31) != offset_register or
        ((offset_add >> 5) & 31) != (anchor & 31) or
        (offset_add & 31) != ((branch >> 5) & 31)):
        return []

    add_pos = offset_add_pos - 12
    add_low = word_at(add_pos)
    if add_low & 0xffe0ffe0 == 0xaa0003e0 and add_low & 31 not in (table_register, selector):
        add_pos -= 4  # unrelated MOV between ADD and LDRB
        add_low = word_at(add_pos)
    page_pos = add_pos - 4
    page = word_at(page_pos)
    source_selector = selector
    if page & 0xffe0ffff == (0x2a0003e0 | selector):  # mov Windex, Wsource
        source_selector = (page >> 16) & 31
        page_pos -= 4
        page = word_at(page_pos)
    if (add_low & 0xffc003ff != (0x91000000 | table_register << 5 | table_register) or
        page & 0x9f00001f != (0x90000000 | table_register) or
        selector == table_register):
        return []

    # The compiler can branch into the switch past the default return sequence.
    entry_pos = page_pos
    while entry_pos - 4 >= max(beginning, page_pos - 48):
        previous = word_at(entry_pos - 4)
        if previous & 0xffe0ffff == (0x2a0003e0 | source_selector):
            source_selector = (previous >> 16) & 31
            entry_pos -= 4
        elif (floating_setup_preserves_integer_state(previous) or
                previous & 0xffe0ffe0 == 0xaa0003e0 and previous & 31 != source_selector):
            entry_pos -= 4
        else:
            break
    bounds = []
    distant_bound = forward_bounds.get((entry_pos, source_selector))
    if distant_bound is not None:
        bounds.append(distant_bound)
    for guard_pos in range(entry_pos - 4, max(beginning + 4, entry_pos - 48) - 1, -4):
        guard = word_at(guard_pos)
        condition = guard & 0xff00001f
        enters_switch = (condition == 0x54000009 and  # b.ls forward to the switch
                          guard_pos + ((guard >> 5) & 0x7ffff) * 4 == entry_pos)
        skips_switch = condition == 0x54000008 and guard_pos + 4 == entry_pos  # b.hi
        if not (enters_switch or skips_switch):
            continue
        bound = switch_guard_bound(image, beginning, guard_pos)
        if bound is not None and (bound >> 5) & 31 == source_selector:
            bounds.append(bound)
    for bound in bounds:
        count = ((bound >> 10) & 0xfff) + 1
        table = (((image_base + page_pos) & ~0xfff) + (aarch64_pc_delta(page) << 12) +
                 ((add_low >> 10) & 0xfff))
        table_pos = table - image_base
        if not 0 <= table_pos <= len(image) - count * (2 if halfword else 1):
            continue
        origin = image_base + anchor_pos + aarch64_pc_delta(anchor)
        element = ("h" if halfword else "b") if signed else ("H" if halfword else "B")
        displacements = struct.unpack_from(f"<{count}{element}", image, table_pos)
        cases = [origin + displacement * 4 for displacement in displacements]
        if all(lo <= target < hi and target % 4 == 0 for target in cases):
            return cases
    return []


def switch_setup_preserves(instructions, registers):
    for word in instructions:
        if word == 0x2f00e400 or floating_setup_preserves_integer_state(word):  # movi d0, #0
            continue
        if word & 31 in registers:
            return False
        if (word & 0x3fc00000 == 0x11000000 or  # add/sub immediate without NZCV updates
                word & 0x7fe0ffe0 == 0x2a0003e0 or  # mov W/X register
                word & 0x7f8003e0 == 0x320003e0 or  # mov immediate (ORR Wd/Xd, WZR/XZR, #imm)
                word & 0x7f800000 in (0x12800000, 0x52800000) or  # movn/movz immediate
                word & 0x3fc00000 == 0x39400000):  # ldr unsigned immediate
            continue
        if word & 0x7fc00000 != 0x29400000 or (word >> 10) & 31 in registers:  # ldp without writeback
            return False
    return True


def hoisted_word_table(instructions, load_index, table_register, index_register):
    """Find a callee-saved table address prepared before a bounded W-index switch."""
    if not 19 <= table_register <= 28 or index_register == table_register:
        return None
    # The W index is either explicitly extended after the guard or defined by
    # a 32-bit SUB immediately before the CMP (switches with a nonzero first case).
    guard_index = load_index - 1
    extend = instructions[guard_index]
    if extend & 0xfffffc1f == 0x92407c00 | index_register:
        guard_index -= 1
        selector = (extend >> 5) & 31
    else:
        selector = index_register
        normalize, compare = instructions[guard_index - 2:guard_index]
        if (normalize & 0xffc0001f != 0x51000000 | selector or
            compare & 0xffc003ff != 0x7100001f | selector << 5):
            return None
    if instructions[guard_index] & 0xff00001f != 0x54000008 or selector == 31:
        return None

    # Walk back through straight-line setup only. BL preserves X19-X28.
    add_index = None
    for i in range(guard_index - 1, -1, -1):
        word = instructions[i]
        if add_index is None and word & 0xffc003ff == 0x91000000 | table_register << 5 | table_register:
            add_index = i
        elif add_index is not None and word & 0x9f00001f == 0x90000000 | table_register:
            return i, add_index, guard_index, selector
        elif (word & 0xfc000000 == 0x94000000 or  # bl
              word & 0xffc0001f == 0x7100001f or  # cmp Wn, #imm
              word & 0xffc00000 == 0xf9000000 or  # str Xn, unsigned offset
              word & 0x3f800000 == 0x3d800000 or  # ldr/str Qn, unsigned offset
              word & 0x3f800000 == 0x2d000000):   # FP pair, no writeback
            continue
        elif word & 31 == table_register or (
                word & 0x9f000000 != 0x90000000 and  # adrp
                word & 0xff800000 != 0xb2000000 and  # orr Xd, Xn, #imm
                not switch_setup_preserves((word,), (table_register,))):
            return None
    return None


def relative_jump_tables(image, image_base, code_ranges):
    """Find bounded AArch64 switches that load signed offsets from a table."""
    import re

    tables = {}
    branch_register = re.compile(rb"[\x00\x20\x40\x60\x80\xa0\xc0\xe0][\x00-\x03]\x1f\xd6")
    branch_lower_or_same = re.compile(rb"[\x09\x29\x49\x69\x89\xa9\xc9\xe9]..\x54", re.DOTALL)
    for lo, hi in code_ranges:
        beginning, end = lo - image_base, hi - image_base
        forward_bounds = {}
        for match in branch_lower_or_same.finditer(image, beginning + 4, end):
            pos = match.start()
            if pos & 3:
                continue
            guard = struct.unpack_from("<I", image, pos)[0]
            displacement = (guard >> 5) & 0x7ffff
            if not (0 < displacement < 0x40000 and pos + displacement * 4 < end):
                continue
            bound = switch_guard_bound(image, beginning, pos)
            if bound is not None:
                forward_bounds[pos + displacement * 4, (bound >> 5) & 31] = bound
        for match in branch_register.finditer(image, beginning + 44, end):
            pos = match.start()
            if pos & 3:
                continue
            window_start = max(beginning, pos - 128)
            instructions = struct.unpack_from(f"<{(pos - window_start) // 4 + 1}I", image, window_start)
            branch = instructions[-1]
            # ADD with SXTB/SXTH, LSL or UXTW #2 (signed and unsigned compact offsets).
            if any(word & 0xffe0fc00 in (0x8b208800, 0x8b20a800, 0x8b000800, 0x8b204800)
                   for word in instructions[-5:-1]):
                cases = compact_jump_targets(image, image_base, lo, hi, pos, forward_bounds)
                if cases:
                    tables[image_base + pos] = sorted(set(cases))
                    continue
            jump_register = (branch >> 5) & 31
            offset_add_index = next((i for i in range(len(instructions) - 2, len(instructions) - 6, -1)
                                     if instructions[i] & 0xffe0fc1f == 0x8b000000 | jump_register), None)
            if offset_add_index is None:
                continue
            add_offset = instructions[offset_add_index]

            # Stack address setup can separate the table load, offset add, and branch.
            load_index = next((i for i in range(offset_add_index - 1, max(4, len(instructions) - 10), -1)
                               if instructions[i] & 0xffe0fc00 == 0xb8a07800), None)
            if load_index is None:
                continue
            load = instructions[load_index]
            table_register = (load >> 5) & 31
            index_register = (load >> 16) & 31
            offset_register = load & 31
            if (table_register == offset_register or
                sorted(((add_offset >> 5) & 31, (add_offset >> 16) & 31)) !=
                sorted((table_register, offset_register))):
                continue
            # Code in the switch can initialize unrelated registers before branching.
            if (not switch_setup_preserves(instructions[load_index + 1:offset_add_index],
                                           (table_register, offset_register)) or
                not switch_setup_preserves(instructions[offset_add_index + 1:-1], (jump_register,))):
                continue

            add_index = load_index - 1
            address_register = table_register
            copy = instructions[add_index]
            if (copy & 0xffe0ffff) == (0xaa0003e0 | table_register):  # mov Xtable, Xaddress
                address_register = (copy >> 16) & 31
                add_index -= 1
            add_low = instructions[add_index]
            hoisted = None
            if (add_low & 0xffc003ff) != (0x91000000 | address_register << 5 | address_register):
                hoisted = hoisted_word_table(instructions, load_index, table_register, index_register)
                if not hoisted:
                    continue
                page_index, add_index, guard_index, source_register = hoisted
                add_low = instructions[add_index]
            else:
                page_index = add_index - 1
                source_register = index_register
                possible_move = instructions[page_index]
                if (possible_move & 0xffe0ffff) == (0x2a0003e0 | index_register):
                    source_register = (possible_move >> 16) & 31
                    page_index -= 1
                guard_index = page_index - 1
                possible_move = instructions[guard_index]
                if (page_index == add_index - 1 and
                    (possible_move & 0xffe0ffff) == (0x2a0003e0 | index_register)):
                    source_register = (possible_move >> 16) & 31
                    guard_index -= 1
            page = instructions[page_index]
            guard = instructions[guard_index]
            if (page & 0x9f00001f) != (0x90000000 | address_register):
                continue

            page_pos = window_start + page_index * 4
            if (guard & 0xff00001f) == 0x54000008:  # b.hi past the switch
                # Aggregate initialization can schedule stores and address setup between CMP and B.HI.
                bound_index = guard_index - 1
                while bound_index > max(0, guard_index - 16):
                    word = instructions[bound_index]
                    single_store = word & 0xffe00000 == 0xf8000000
                    writes_back = word & 0xc00 in (0x400, 0xc00)
                    changes_selector = writes_back and (word >> 5) & 31 == source_register
                    unrelated_eor = word & 0x7f800000 == 0x52000000 and word & 31 != source_register
                    unrelated_and = word & 0x7f800000 == 0x12000000 and word & 31 != source_register
                    unrelated_move = (word & 0x7fe0ffe0) == 0x2a0003e0 and word & 31 != source_register
                    # ADD/SUB immediate without flag updates preserves the guard's NZCV.
                    unrelated_arithmetic = word & 0xbfc00000 == 0x91000000 and word & 31 != source_register
                    clears_float = word & 0xffffffe0 == 0x1e2703e0  # fmov Sd, wzr
                    if not ((single_store and not changes_selector) or
                            word & 0x3fc00000 == 0x39000000 or
                            word & 0xffc00000 == 0xa9000000 or unrelated_eor or unrelated_and or unrelated_move or
                            unrelated_arithmetic or clears_float):
                        break
                    bound_index -= 1
                if bound_index < 0:
                    continue
                bound = instructions[bound_index]
                # The selector can be a 64-bit size_t, guarded by CMP Xn rather than CMP Wn.
                if (bound & 0x7fc003ff) != (0x7100001f | source_register << 5) or (hoisted and bound >> 31):
                    continue
            else:
                # An out-of-line switch can be entered by a distant B.LS.
                bound = forward_bounds.get((page_pos, source_register))
                if bound is None:
                    continue
            count = ((bound >> 10) & 0xfff) + 1
            page_delta = aarch64_pc_delta(page)
            page_pc = image_base + page_pos
            table = (page_pc & ~0xfff) + (page_delta << 12) + ((add_low >> 10) & 0xfff)
            table_pos = table - image_base
            if not 0 <= table_pos <= len(image) - count * 4:
                continue

            cases = [table + displacement for displacement in struct.unpack_from(f"<{count}i", image, table_pos)]
            if all(lo <= target < hi and target % 4 == 0 for target in cases):
                tables[image_base + pos] = sorted(set(cases))
    return tables


def framed_function_entries(image, image_base, code_ranges):
    """Find frame prologues beyond an unconditional jump or return."""
    import re

    entries = []
    frame_push = re.compile(rb"\xfd[\x7b\xfb][\x80-\xbf]\xa9")  # stp x29, x30, [sp, #-n]!
    for lo, hi in code_ranges:
        for match in frame_push.finditer(image, lo - image_base + 4, hi - image_base):
            pos = match.start()
            if pos & 3:
                continue
            previous = struct.unpack_from("<I", image, pos - 4)[0]
            if previous & 0xfc000000 == 0x14000000 or previous == 0xd65f03c0:
                entries.append(image_base + pos)
    return entries


def main(argv):
    if len(argv) < 3:
        die("usage: elf-image.py <layout> <out.img> [--stubs <count|auto>] [--stubs-out <file>]\n"
            "                        [--symbols-out <file> --want a,b,...] [--imports-out <file>]\n"
            "                        [--weak-host a,b,...]")
    layout, out = argv[1], argv[2]
    imports_out = None
    stubs_out = None
    symbols_out = None
    want = []
    host_symbols = set()
    stub_arg = None
    reserved = {}   # stub number -> host symbol the build intercepts even though it is defined
    rest = argv[3:]
    while rest:
        if rest[0] == "--imports-out" and len(rest) > 1:
            imports_out = rest[1]
            rest = rest[2:]
        elif rest[0] == "--stubs-out" and len(rest) > 1:
            stubs_out = rest[1]
            rest = rest[2:]
        elif rest[0] == "--symbols-out" and len(rest) > 1:
            symbols_out = rest[1]
            rest = rest[2:]
        elif rest[0] == "--want" and len(rest) > 1:
            want += [n for n in rest[1].split(",") if n]
            rest = rest[2:]
        elif rest[0] == "--weak-host" and len(rest) > 1:
            host_symbols.update(n for n in rest[1].split(",") if n)
            rest = rest[2:]
        elif rest[0] == "--stubs" and len(rest) > 1:
            stub_arg = rest[1]
            rest = rest[2:]
        elif rest[0] == "--reserve" and len(rest) > 1:
            for item in rest[1].split(","):
                if not item:
                    continue
                index, _, name = item.partition("=")
                if not name:
                    die("--reserve wants index=name, not %r" % item)
                reserved[int(index, 0)] = name
            rest = rest[2:]
        else:
            die("unknown argument: %s" % rest[0])

    libs = []
    for path, base in layout_entries(layout):
        try:
            with open(path, "rb") as f:
                libs.append({"path": path, "base": base, "elf": Elf(f.read(), path)})
        except OSError as e:
            die("cannot read %s: %s" % (path, e))

    image, image_base = build_image(libs)
    highest = max(l["base"] + l["span"] for l in libs)
    stub_base = (highest + STUB_ALIGN - 1) & ~(STUB_ALIGN - 1)

    # The layout's symbol table: what a relocation from any library can resolve against,
    # in load order, first definition wins -- the same rule the loader applies. TLS symbols
    # are excluded: their value is an offset in the thread block, not an address.
    defined = {}
    report_symbols = {}
    library_symbols = {}
    for l in libs:
        name = os.path.basename(l["path"])
        for sym in l["symbols"]:
            if not sym["name"] or sym["kind"] == STT_TLS:
                continue
            if not sym["defined"]:
                if sym["binding"] != STB_WEAK:
                    host_symbols.add(sym["name"])
                continue
            address = l["base"] + sym["value"]
            entry = {
                "kind": ("func" if sym["kind"] == STT_FUNC
                         else "object" if sym["kind"] == STT_OBJECT else "other"),
                "size": sym["size"], "address": address}
            library_symbols.setdefault(f'{name}:{sym["name"]}', entry)
            defined.setdefault(sym["name"], address)
            report_symbols.setdefault(sym["name"], entry)

    imports = []
    counts = {}
    relocated = set() if symbols_out else None
    for l in libs:
        for r_type, n in apply_relocations(l, image, defined, host_symbols, imports, relocated).items():
            counts[r_type] = counts.get(r_type, 0) + n

    # Host calls: one numbered stub each, in name order so a rebuild of the same guests
    # produces the same numbering. Stub 0 is never handed out (the runtime's convention).
    # --reserve pins numbers the build intercepts by patching a definition's entry, which no
    # relocation points at (the mod's own A64HookFunction, for one).
    names = sorted({i["symbol"] for i in imports})
    stub_count = 0
    if (stub_arg is not None and stub_arg != "0") or reserved:
        if stub_arg is None or stub_arg == "auto":
            base_count = 1 << max(8, len(names).bit_length())
        else:
            try:
                base_count = int(stub_arg, 0)
            except ValueError:
                die("--stubs %r is not a number or 'auto'" % stub_arg)
            if base_count <= len(names):
                die("%d stub(s) cannot cover %d host symbol(s)" % (base_count, len(names)))
        stub_count = max([base_count] + [i + 1 for i in reserved])
        if stub_count > 65536:
            die("stub %d is past what svc #imm can name" % (stub_count - 1))
        if any(i <= len(names) for i in reserved):
            die("a reserved stub overlaps the automatically numbered imports")
        stubs = {name: stub_base + (i + 1) * 8 for i, name in enumerate(names)}
        for imp in imports:
            patch(image, imp["address"] - image_base, stubs[imp["symbol"]], "stub")
            imp["stub"] = stubs[imp["symbol"]]
        # The page itself: the guest's memory holds the same `svc; ret` bytes the runtime's
        # stub page does, and the host's arena covers them.
        if stub_base - image_base + stub_count * 8 > len(image):
            image.extend(b"\0" * (stub_base - image_base + stub_count * 8 - len(image)))
        image[stub_base - image_base:stub_base - image_base + stub_count * 8] = \
            stub_page(stub_base, stub_count)

    with open(out, "wb") as f:
        f.write(image)
    if imports_out:
        with open(imports_out, "w", encoding="utf-8") as f:
            json.dump({"base": image_base, "imports": imports}, f, indent=2)
            f.write("\n")
    if stubs_out:
        # position = stub number; the first is unused, as in the runtime's stub page
        table = [None] * stub_count
        for i, name in enumerate(names):
            table[i + 1] = name
        for i, name in reserved.items():
            table[i] = name
        with open(stubs_out, "w", encoding="utf-8") as f:
            json.dump({"base": stub_base, "count": stub_count, "stubs": table}, f, indent=2)
            f.write("\n")
    if symbols_out:
        available = {**report_symbols, **library_symbols}
        missing = [n for n in want if n not in available]
        if missing:
            die("the layout defines no %s" % ", ".join(missing))
        # Function pointers in relocated data can target local routines
        # absent from the dynamic symbols and unwind tables.
        code_ranges = [(l["base"] + ph["vaddr"], l["base"] + ph["vaddr"] + ph["filesz"])
                       for l in libs for ph in l["elf"].phdrs
                       if ph["type"] == PT_LOAD and ph["flags"] & 1 and ph["filesz"]]
        code_relocations = sorted(address for address in relocated if address % 4 == 0 and
                                  any(lo <= address < hi for lo, hi in code_ranges))
        jump_tables = relative_jump_tables(image, image_base, code_ranges)
        with open(symbols_out, "w", encoding="utf-8") as f:
            json.dump({"image_base": image_base, "image_span": len(image),
                       "stub_base": stub_base if stub_count else 0,
                       "stub_count": stub_count,
                       "code_relocations": code_relocations,
                       "jump_tables": {f"0x{pc:x}": targets for pc, targets in jump_tables.items()},
                       "jump_targets": sorted({target for targets in jump_tables.values() for target in targets}),
                       "function_prologues": framed_function_entries(image, image_base, code_ranges),
                       "symbols": {n: available[n] for n in want},
                       "libraries": {os.path.basename(l["path"]): {"base": l["base"], "span": l["span"]}
                                     for l in libs},
                       "constructors": {os.path.basename(l["path"]): list(constructors(l, image))
                                        for l in libs}}, f, indent=2)
            f.write("\n")

    distinct = sorted({i["symbol"] for i in imports})
    report = {
        "base": image_base,
        "span": len(image),
        "image_sha256": hashlib.sha256(image).hexdigest(),
        "libraries": [{"path": l["path"], "base": l["base"], "span": l["span"],
                       "sha256": hashlib.sha256(l["elf"].data).hexdigest(),
                       "segments": l["segments"]} for l in libs],
        "relocations": sum(counts.values()),
        "by_type": {RELOC_NAMES.get(k, "type_%d" % k): v
                    for k, v in sorted(counts.items()) if v and k != R_AARCH64_NONE},
        "imports": {"patches": len(imports), "symbols": len(distinct),
                    "names": distinct},
        "stub_base": stub_base if stub_count else 0,
        "stub_count": stub_count,
        "symbols": report_symbols,
    }
    json.dump(report, sys.stdout, indent=2)
    sys.stdout.write("\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
