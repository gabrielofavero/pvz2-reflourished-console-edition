"""Regression tests for AArch64 switch discovery."""
# SPDX-License-Identifier: GPL-2.0-only
from pathlib import Path
import runpy
import struct
import unittest


relative_jump_tables = runpy.run_path(str(Path(__file__).with_name("elf-image.py")))["relative_jump_tables"]


class JumpTableTests(unittest.TestCase):
    def switch_image(self, halfword, entries):
        image = bytearray(0x1000)
        words = (
            0x7100091F,  # cmp w8, #2
            0x54000168,  # b.hi default
            0x90000009,  # adrp x9, table page
            0x91280129,  # add x9, x9, #0xa00
            0x1000008A,  # adr x10, cases (0x60)
            0x7868792B if halfword else 0x3868692B,  # ldrh/ldrb w11, [x9, x8, lsl ...]
            0x8B0B094A,  # add x10, x10, x11, lsl #2
            0xD61F0140,  # br x10
        )
        struct.pack_into("<8I", image, 0x40, *words)
        struct.pack_into("<3H" if halfword else "<3B", image, 0xA00, *entries)
        return image

    def test_unsigned_byte(self):
        tables = relative_jump_tables(self.switch_image(False, (0, 2, 128)), 0, [(0, 0x900)])
        self.assertEqual(tables, {0x5C: [0x60, 0x68, 0x260]})

    def test_unsigned_halfword(self):
        tables = relative_jump_tables(self.switch_image(True, (0, 2, 256)), 0, [(0, 0x900)])
        self.assertEqual(tables, {0x5C: [0x60, 0x68, 0x460]})

    def test_signed_halfword_with_load_before_anchor(self):
        image = self.switch_image(True, (0, 2, 0xFFFF))
        struct.pack_into("<3I", image, 0x50,
                         0x7868592B, 0x1000006A, 0x8B2BA94A)
        tables = relative_jump_tables(image, 0, [(0, 0x900)])
        self.assertEqual(tables, {0x5C: [0x5C, 0x60, 0x68]})

    def test_rejects_table_with_non_code_destination(self):
        tables = relative_jump_tables(self.switch_image(True, (0, 2, 0xFFFF)), 0, [(0, 0x900)])
        self.assertEqual(tables, {})

    def distant_compact_switch(self, bound=0xF100151F, guard_target=0x500):
        # libRFLib.so+0x243fa8: CMP x8,#5; B.LS to the switch 0x478 bytes away.
        image = bytearray(0x1000)
        struct.pack_into("<2I", image, 0x40, bound,
                         0x54000009 | ((guard_target - 0x44) // 4) << 5)
        struct.pack_into("<6I", image, 0x500,
                         0x90000009, 0x91280129,  # adrp/add x9, table at 0xa00
                         0x1000008A, 0x3868692B,  # adr x10,cases; ldrb w11,[x9,x8]
                         0x8B0B094A, 0xD61F0140)  # add x10,x10,x11,lsl #2; br x10
        struct.pack_into("<6B", image, 0xA00, 0, 0, 35, 40, 47, 53)
        return image

    def interpolation_switch(self):
        # libPVZ2.so+0x1884758, with the table relocated into the fixture.
        image = bytearray(0x1000)
        struct.pack_into("<6I", image, 0x40,
                         0x710020BF, 0x1E223871, 0xBD400472, 0xBD400490,
                         0x1E311821, 0x540002C9)
        struct.pack_into("<6I", image, 0xAC,
                         0x90000003, 0x91280063, 0x38654863, 0x10000064,
                         0x8B238883, 0xD61F0060)
        image[0xA00:0xA09] = bytes((115, 101, 93, 75, 72, 59, 51, 38, 122))
        return image

    def test_distant_guard_with_interpolation_before_branch(self):
        tables = relative_jump_tables(self.interpolation_switch(), 0, [(0, 0x900)])
        self.assertEqual(tables, {0xC0: [0x15C, 0x190, 0x1B0, 0x1E4, 0x1F0,
                                         0x238, 0x258, 0x290, 0x2AC]})

    def test_interpolation_guard_rejects_modified_flags_or_selector(self):
        for word in (0x1E202000, 0x2A0003E5):  # fcmp s0,s0 or mov w5,w0
            with self.subTest(word=word):
                image = self.interpolation_switch()
                struct.pack_into("<I", image, 0x48, word)
                self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def test_compact_table_with_distant_64_bit_guard(self):
        self.assertEqual(relative_jump_tables(self.distant_compact_switch(), 0, [(0, 0x900)]),
                         {0x514: [0x518, 0x5A4, 0x5B8, 0x5D4, 0x5EC]})

    def test_compact_table_with_distant_32_bit_guard(self):
        image = self.distant_compact_switch(bound=0x7100151F)
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]),
                         {0x514: [0x518, 0x5A4, 0x5B8, 0x5D4, 0x5EC]})

    def test_distant_guard_must_match_selector_and_switch_entry(self):
        for bound, target in ((0xF100153F, 0x500), (0xF100151F, 0x504)):
            with self.subTest(bound=hex(bound), target=hex(target)):
                image = self.distant_compact_switch(bound, target)
                self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def test_distant_compact_table_must_stay_in_code(self):
        image = self.distant_compact_switch()
        struct.pack_into("<B", image, 0xA05, 255)
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def scheduled_compact_switch(self, move=0x52800028):
        # libRFLib.so+0x244e00: a store between CMP/B.HI and MOV w8,#1 before BR.
        image = bytearray(0x1000)
        struct.pack_into("<10I", image, 0x40,
                         0xF100151F, 0xF9000FE9, 0x540007C8,
                         0x90000009, 0x91280129, 0x100000AA,
                         0x3868692B, 0x8B0B094A, move, 0xD61F0140)
        struct.pack_into("<6B", image, 0xA00, 0, 0, 35, 40, 47, 53)
        return image

    def test_compact_switch_with_scheduled_store_and_immediate(self):
        self.assertEqual(relative_jump_tables(self.scheduled_compact_switch(), 0, [(0, 0x900)]),
                         {0x64: [0x68, 0xF4, 0x108, 0x124, 0x13C]})

    def test_scheduled_compact_immediate_must_preserve_branch_register(self):
        image = self.scheduled_compact_switch(move=0x5280002A)  # mov w10,#1
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def test_scheduled_compact_setup_must_preserve_flags(self):
        image = self.scheduled_compact_switch()
        struct.pack_into("<I", image, 0x44, 0xF100153F)  # cmp x9,#5 overwrites NZCV
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def floating_compact_switch(self):
        # libRFLib.so+0x27f9f0: conversions around the guard and BR, FP LDP before ADRP.
        image = bytearray(0x1000)
        struct.pack_into("<13I", image, 0x40,
                         0x71001D1F, 0x5E21D800, 0x5E21D821, 0x54000F28,
                         0x2D451002, 0x90000009, 0x91280129, 0x100000CA,
                         0x3868692B, 0x8B0B094A, 0x5E21D843, 0x5E21D882, 0xD61F0140)
        struct.pack_into("<8B", image, 0xA00, 0, 7, 11, 14, 17, 20, 23, 26)
        return image

    def test_compact_switch_with_scheduled_float_setup(self):
        self.assertEqual(relative_jump_tables(self.floating_compact_switch(), 0, [(0, 0x900)]),
                         {0x70: [0x74, 0x90, 0xA0, 0xAC, 0xB8, 0xC4, 0xD0, 0xDC]})

    def test_scheduled_float_setup_must_not_change_integer_flags(self):
        image = self.floating_compact_switch()
        struct.pack_into("<I", image, 0x48, 0x1E202000)  # fcmp s0,s0
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def test_scheduled_float_load_must_not_write_back_selector(self):
        image = self.floating_compact_switch()
        struct.pack_into("<I", image, 0x50, 0x2CC11102)  # ldp s2,s4,[x8],#8
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def copied_selector_switch(self, source=3):
        # libRFLib.so+0x230c2c: STP after CMP, MOV w8,w3 between ADRP and ADD.
        image = bytearray(0x1000)
        struct.pack_into("<10I", image, 0x40,
                         0x7100107F, 0x290252A8, 0x54000FC8,
                         0x90000009, 0x2A0003E8 | source << 16, 0x91280129,
                         0x1000008A, 0x3868692B, 0x8B0B094A, 0xD61F0140)
        struct.pack_into("<5B", image, 0xA00, 0, 4, 8, 12, 16)
        return image

    def test_compact_switch_tracks_copied_selector_and_pair_store(self):
        self.assertEqual(relative_jump_tables(self.copied_selector_switch(), 0, [(0, 0x900)]),
                         {0x64: [0x68, 0x78, 0x88, 0x98, 0xA8]})

    def test_copied_selector_must_match_guard(self):
        image = self.copied_selector_switch(source=4)
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def test_compact_guard_with_float_store_and_scheduled_64_bit_move(self):
        image = self.scheduled_compact_switch(move=0xAA0003F3)  # mov x19,x0
        struct.pack_into("<I", image, 0x44, 0xBD006000)  # str s0,[x0,#0x60]
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]),
                         {0x64: [0x68, 0xF4, 0x108, 0x124, 0x13C]})

    def test_compact_guard_with_unrelated_integer_move(self):
        image = self.scheduled_compact_switch(move=0xAA0003F3)
        struct.pack_into("<I", image, 0x44, 0xAA1F03E0)  # mov x0,xzr
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]),
                         {0x64: [0x68, 0xF4, 0x108, 0x124, 0x13C]})

    def test_hoisted_gameplay_word_table(self):
        # libPVZ2.so+0xe28504. Keep the original instruction spacing and
        # relocate the table to the first page of this small fixture.
        image = bytearray(0x1000)
        words = (
            0x9000001B, 0xAD0287E0, 0x3DC14D00, 0xF0006E68, 0x3DC26121, 0xAA1F03F9,
            0x3D801FE0, 0x3DC26500, 0xF0006E68, 0x91008274, 0x910143F5, 0xAD0103E1,
            0x3DC26900, 0x910083E8, 0xB27D011A, 0x9107537B, 0x3D8013E0, 0x97FAF22F,
            0xF940066C, 0xB9444008, 0xB9444409, 0xB944480A, 0xB9444C0B, 0x2D430181,
            0x71000F3F, 0xF9000FFF, 0x540001A8, 0x92407F2C, 0xB8AC7B6C, 0x8B1B018C,
            0xD61F0180,
        )
        struct.pack_into("<31I", image, 0x48C, *words)
        targets = (0x508, 0x520, 0x50C, 0x514)
        struct.pack_into("<4i", image, 0x1D4, *(target - 0x1D4 for target in targets))
        ranges = [(0x400, 0x900)]
        self.assertEqual(relative_jump_tables(image, 0, ranges), {0x504: sorted(targets)})
        for offset, instruction in (
            (0x4D4, 0xF940067B),  # ldr x27, [x19, #8] overwrites the table
            (0x4EC, 0x71000F1F),  # cmp w24, #3 bounds the wrong register
            (0x4F8, 0x92407F0C),  # and x12, x24, #0xffffffff
            (0x4CC, 0x14000002),  # branch across the call
        ):
            with self.subTest(offset=hex(offset)):
                changed = image.copy()
                struct.pack_into("<I", changed, offset, instruction)
                self.assertEqual(relative_jump_tables(changed, 0, ranges), {})

    def test_relative_word_table_with_64_bit_selector(self):
        image = bytearray(0x1000)
        struct.pack_into("<7I", image, 0x40,
                         0xF100091F,  # cmp x8, #2
                         0x54000268,  # b.hi default (0x90)
                         0x90000009,  # adrp x9, table page
                         0x91280129,  # add x9, x9, #0xa00
                         0xB8A87928,  # ldrsw x8, [x9, x8, lsl #2]
                         0x8B090108,  # add x8, x8, x9
                         0xD61F0100)  # br x8
        struct.pack_into("<3i", image, 0xA00, 0x60 - 0xA00, 0x68 - 0xA00, 0x90 - 0xA00)
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {0x58: [0x60, 0x68, 0x90]})

    def test_hoisted_word_table_with_normalized_selector(self):
        # Gameplay switch at libPVZ2.so+0xecf398, with case values starting at 4.
        image = bytearray(0x1000)
        words = (0x90000017,  # adrp x23, table page
                 0xfd416108,  # ldr d8, [x8, #0x2c0]
                 0x912802f7,  # add x23, x23, #0xa00
                 0x9100435b,  # add x27, x26, #0x10
                 0x51001308,  # sub w8, w24, #4
                 0x7100091f,  # cmp w8, #2
                 0x54000348,  # b.hi default
                 0xb8a87ae8,  # ldrsw x8, [x23, x8, lsl #2]
                 0x8b170108,  # add x8, x8, x23
                 0xd61f0100)  # br x8
        struct.pack_into("<10I", image, 0x40, *words)
        targets = [0x70, 0x98, 0xc0]
        struct.pack_into("<3i", image, 0xa00, *(target - 0xa00 for target in targets))
        ranges = [(0, 0x900)]
        self.assertEqual(relative_jump_tables(image, 0, ranges), {0x64: targets})
        for normalize in (0xd1001308, 0x51001309):  # SUB X8 or a write to W9
            with self.subTest(normalize=hex(normalize)):
                struct.pack_into("<I", image, 0x50, normalize)
                self.assertEqual(relative_jump_tables(image, 0, ranges), {})

    def test_hoisted_word_table_across_scalar_float_setup(self):
        # libPVZ2.so+0x785e10, with the table relocated into the fixture.
        image = bytearray(0x1000)
        struct.pack_into("<14I", image, 0x40,
                         0x90000017,  # adrp x23, table page
                         0x91018274,  # add x20, x19, #0x60
                         0x912802f7,  # add x23, x23, #0xa00
                         0x1e2f1008,  # fmov s8, #1.5
                         0x90000018,  # adrp x24, unrelated page
                         0x321f03fa,  # orr w26, wzr, #2
                         0x1e2c1017,  # fmov s23, #0.5 (shares the table register number)
                         0x1e2e100b,  # fmov s11, #1.0
                         0x5280013c,  # mov w28, #9
                         0x51000768,  # sub w8, w27, #1
                         0x71001d1f,  # cmp w8, #7
                         0x540004a8,  # b.hi 0x100
                         0xb8a87ae8,  # ldrsw x8, [x23, x8, lsl #2]
                         0x8b170108)  # add x8, x8, x23
        struct.pack_into("<I", image, 0x78, 0xd61f0100)  # br x8
        cases = (0x7c, 0x100, 0x100, 0x100, 0x100, 0x90, 0xa0, 0xb0)
        struct.pack_into("<8i", image, 0xa00, *(target - 0xa00 for target in cases))
        ranges = [(0, 0x900)]
        self.assertEqual(relative_jump_tables(image, 0, ranges), {0x78: sorted(set(cases))})
        struct.pack_into("<I", image, 0x58, 0x1e260117)  # fmov w23, s8 clobbers the table base
        self.assertEqual(relative_jump_tables(image, 0, ranges), {})

    def relative_word_image_with_immediate(self, immediate=0x320003E0):
        # libPVZ2.so+0x71d720: a size_t switch with a scheduled return-value initialization.
        image = bytearray(0x1000)
        struct.pack_into("<9I", image, 0x40,
                         0xF100153F,  # cmp x9, #5
                         0xF81D83AA,  # stur x10, [x29, #-40]
                         0x54000288,  # b.hi default (0x98)
                         0x9000000A,  # adrp x10, table page
                         0x9128014A,  # add x10, x10, #0xa00
                         0xB8A97949,  # ldrsw x9, [x10, x9, lsl #2]
                         immediate,  # mov w0, #1 (ORR w0, wzr, #1)
                         0x8B0A0129,  # add x9, x9, x10
                         0xD61F0120)  # br x9
        targets = (0x64, 0x70, 0x80, 0x98, 0xA0, 0xB0)
        struct.pack_into("<6i", image, 0xA00, *(target - 0xA00 for target in targets))
        return image, list(targets)

    def test_relative_word_table_with_scheduled_immediate(self):
        image, targets = self.relative_word_image_with_immediate()
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {0x60: targets})

    def test_scheduled_immediate_must_preserve_switch_registers(self):
        for instruction in (0x320003E9, 0x320003EA):  # mov w9/w10, #1 clobbers offset/table
            with self.subTest(instruction=hex(instruction)):
                image, _ = self.relative_word_image_with_immediate(instruction)
                self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def award_switch_image(self, arithmetic=0xD1072138):
        # libPVZ2.so+0x13ead94 schedules SUB x24, x9, #0x1c8 after CMP.
        image = bytearray(0x1000)
        struct.pack_into("<8I", image, 0x40,
                         0x71002D1F, arithmetic, 0x54000808,
                         0x90000009, 0x91280129, 0xB8A87928,
                         0x8B090108, 0xD61F0100)
        targets = list(range(0x80, 0xB0, 4))
        struct.pack_into("<12i", image, 0xA00, *(target - 0xA00 for target in targets))
        return image, targets

    def test_award_table_with_scheduled_subtraction(self):
        image, targets = self.award_switch_image()
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {0x5C: targets})

    def test_scheduled_subtraction_preserves_selector_and_flags(self):
        for instruction in (0xD1072128, 0xF1072138):  # SUB x8 / SUBS x24
            with self.subTest(instruction=hex(instruction)):
                image, _ = self.award_switch_image(instruction)
                self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})

    def test_word_switch_with_scheduled_bit_clear_and_stores(self):
        # libPVZ2.so+0x13eef58: CMP is separated from B.HI by a non-flag-setting
        # AND and three stores, with a copied selector in the switch body.
        image = bytearray(0x1000)
        targets = (0x80, 0x90, 0xA0, 0xB0, 0xC0, 0xD0)
        words = (0x710016BF, 0x121F7909, 0xB9002A69, 0xB9000E95, 0x39002297,
                 0x540005C8, 0x9000000A, 0x2A1503E9, 0x9128014A,
                 0xB8A97949, 0x8B0A0129, 0xD61F0120)
        struct.pack_into('<12I', image, 0x40, *words)
        struct.pack_into('<6i', image, 0xA00, *(target - 0xA00 for target in targets))
        self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {0x6C: list(targets)})
        for instruction in (0x121F7915, 0x721F7909):  # AND w21 / ANDS w9
            struct.pack_into('<I', image, 0x44, instruction)
            self.assertEqual(relative_jump_tables(image, 0, [(0, 0x900)]), {})


if __name__ == "__main__":
    unittest.main()
