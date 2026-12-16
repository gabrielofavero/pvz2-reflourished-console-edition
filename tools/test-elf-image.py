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


if __name__ == "__main__":
    unittest.main()
