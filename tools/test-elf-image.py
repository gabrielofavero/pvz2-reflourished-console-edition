"""Regression tests for AArch64 switch discovery."""
# SPDX-License-Identifier: MIT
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


if __name__ == "__main__":
    unittest.main()
