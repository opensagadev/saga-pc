"""Unmapped-byte classes and the names derivable from constant bytes."""

import collections
import struct
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from tools import unmapped
from tools.decomp import literals


class LiteralNameTests(unittest.TestCase):
    def test_narrow_name_carries_length_and_crc(self):
        data = b"bad allocation\0"
        self.assertEqual(literals.literal_name(data, False), "??_C@_0P@GHFPNOJB@bad?5allocation?$AA@")
        self.assertEqual(unmapped.parse_literal_name("??_C@_0P@GHFPNOJB@bad?5allocation?$AA@"),
                         (False, 15, literals.literal_crc(data)))

    def test_short_lengths_use_one_digit(self):
        name = literals.literal_name(b"\n\0", False)
        self.assertTrue(name.startswith("??_C@_01"), name)
        self.assertEqual(unmapped.derived_size(name), 2)

    def test_leading_zero_crc_digits_are_dropped(self):
        name = "??_C@_06PHCLEL@door4r?$AA@"
        wide, length, crc = unmapped.parse_literal_name(name)
        self.assertEqual((wide, length), (False, 7))
        self.assertLess(crc, 1 << 28)

    def test_narrow_prefix_truncates_at_32_bytes(self):
        data = b" [over 512 unique chars - too many]\0"
        name = literals.literal_name(data, False)
        self.assertTrue(name.endswith("?5too?5ma@"), name)
        self.assertEqual(unmapped.derived_size(name), len(data))

    def test_wide_prefix_shows_twenty_characters_high_byte_first(self):
        data = "bloom/dof\0".encode("utf-16-le")
        self.assertEqual(literals.literal_name(data, True),
                         "??_C@_1BE@DINFAMHB@?$AAb?$AAl?$AAo?$AAo?$AAm?$AA?1?$AAd?$AAo?$AAf?$AA?$AA@")
        long = ("DMUS_S_STRING_TRUNCATED" + "\0").encode("utf-16-le")
        self.assertEqual(literals.literal_name(long, True),
                         "??_C@_1DA@IOHEMNIN@?$AAD?$AAM?$AAU?$AAS?$AA_?$AAS?$AA_?$AAS?$AAT?$AAR"
                         "?$AAI?$AAN?$AAG?$AA_?$AAT?$AAR?$AAU?$AAN?$AAC?$AAA@")

    def test_mismatch_reports_crc_and_terminator(self):
        name = literals.literal_name(b"abc\0", False)
        self.assertIsNone(unmapped.derived_mismatch(name, b"abc\0"))
        self.assertIn("CRC", unmapped.derived_mismatch(name, b"abd\0"))


class ConstantNameTests(unittest.TestCase):
    def test_real_names_are_big_endian_hex(self):
        self.assertEqual(literals.real_name(struct.pack("<f", 1.0)), "__real@3f800000")
        self.assertEqual(literals.real_name(struct.pack("<d", 1.0)), "__real@3ff0000000000000")
        self.assertEqual(unmapped.derived_size("__real@3ff0000000000000"), 8)
        self.assertEqual(unmapped.derived_size("__xmm@" + "0" * 32), 16)
        self.assertIsNone(unmapped.derived_size("_NuRand"))

    def test_float_widened_to_double_is_not_the_double_constant(self):
        data = struct.pack("<d", float(struct.unpack("<f", struct.pack("<f", 0.1))[0]))
        self.assertIsNotNone(unmapped.derived_mismatch("__real@3fb999999999999a", data))
        self.assertIsNone(unmapped.derived_mismatch(literals.real_name(data), data))


class FakeContext(unmapped.Context):
    """A one-section image: .text at 0x1000 followed by .rdata/.data placeholders."""

    def __init__(self, text, mapped, refs=None, records=()):
        self.records = list(records)
        self.base = 0
        self.text_start = 0x1000
        self.text = text
        self.sections = {".text": (0x1000, 0x1000 + len(text), 0x1000 + len(text))}
        self.mapped = unmapped.merge(mapped)
        self.mapped_starts = [a for a, _ in self.mapped]
        self._refs = collections.defaultdict(list, refs or {})

    def read(self, va, size):
        return self.text[va - 0x1000:va - 0x1000 + size]


class TextClassTests(unittest.TestCase):
    def classes(self, ctx):
        return [(a - 0x1000, b - a, cls) for a, b, cls in unmapped.classify_text(ctx)]

    def test_padding_between_mapped_extents(self):
        text = b"\xc3" + b"\xcc" * 15 + b"\xc3" * 16
        ctx = FakeContext(text, [(0x1000, 0x1001), (0x1010, 0x1020)])
        self.assertEqual(self.classes(ctx), [(1, 15, unmapped.TEXT_CLASSES[0])])

    def test_unmapped_function_after_fill(self):
        body = b"\x55\x8b\xec\x5d\xc3"
        text = b"\xc3" + b"\xcc" * 15 + body + b"\xcc" * 11 + b"\xc3" * 16
        refs = {0x1010: [(0x1020, "call")]}
        ctx = FakeContext(text, [(0x1000, 0x1001), (0x1020, 0x1030)], refs)
        self.assertEqual(self.classes(ctx), [
            (1, 15, unmapped.TEXT_CLASSES[1]),
            (16, 5, unmapped.TEXT_CLASSES[4]),
            (21, 11, unmapped.TEXT_CLASSES[2]),
        ])

    def test_initializer_stub_referenced_from_the_crt_table(self):
        body = b"\xb9\x00\x00\x00\x00\xc3"
        text = b"\xc3" + b"\xcc" * 15 + body + b"\xcc" * 10 + b"\xc3" * 16
        records = [{"symbol": "___xc_a", "address": 0x9000, "size": 4},
                   {"symbol": "___xc_z", "address": 0x9010, "size": 4}]
        ctx = FakeContext(text, [(0x1000, 0x1001), (0x1020, 0x1030)], {0x1010: [(0x9008, "data")]}, records)
        self.assertIn((16, 6, unmapped.TEXT_CLASSES[8]), self.classes(ctx))

    def test_unreferenced_identical_copies(self):
        body = b"\x8b\x01\xc3"
        text = b"\xc3" + b"\xcc" * 15 + body + b"\xcc" * 13 + body + b"\xcc" * 13 + b"\xc3" * 16
        ctx = FakeContext(text, [(0x1000, 0x1001), (0x1040, 0x1050)])
        classes = [cls for _, _, cls in self.classes(ctx)]
        self.assertEqual(classes.count(unmapped.TEXT_CLASSES[7]), 2)


class FunctionExtentTests(unittest.TestCase):
    def extents(self, text, mapped, records=()):
        ctx = FakeContext(text, mapped, records=records)
        return [(e.start, e.end, e.kind, e.owner, e.tables) for e in unmapped.function_extents(ctx)]

    def test_two_functions_without_fill_between_them(self):
        # test eax, eax; je +1; ret; ret | xor eax, eax; ret
        text = b"\xc3" + b"\xcc" * 15 + b"\x85\xc0\x74\x01\xc3\xc3" + b"\x33\xc0\xc3" + b"\xcc" * 7 + b"\xc3" * 16
        self.assertEqual(self.extents(text, [(0x1000, 0x1001), (0x1020, 0x1030)]), [
            (0x1010, 0x1016, "function", None, ()), (0x1016, 0x1019, "function", None, ())])

    def test_switch_table_belongs_to_its_function(self):
        # jmp [eax*4 + 0x1018]; ret; dd 0x1017, 0x1017
        body = b"\xff\x24\x85\x18\x10\x00\x00\xc3" + b"\x17\x10\x00\x00" * 2
        text = b"\xc3" + b"\xcc" * 15 + body + b"\xcc" * 16 + b"\xc3" * 16
        self.assertEqual(self.extents(text, [(0x1000, 0x1001), (0x1030, 0x1040)]), [
            (0x1010, 0x1020, "function", None, ((0x1018, 0x1020),))])

    def test_index_table_runs_while_it_indexes_the_jump_table(self):
        # movzx eax, byte [eax + 0x1028]; jmp [eax*4 + 0x1020]; ret; ret | dd 0x101e, 0x101f | db 0, 1, 1
        body = b"\x0f\xb6\x80\x28\x10\x00\x00" + b"\xff\x24\x85\x20\x10\x00\x00" + b"\xc3\xc3" \
            + b"\x1e\x10\x00\x00\x1f\x10\x00\x00" + b"\x00\x01\x01"
        text = b"\xc3" + b"\xcc" * 15 + body + b"\xcc" * 5 + b"\xc3" * 16
        extents = self.extents(text, [(0x1000, 0x1001), (0x1030, 0x1040)])
        self.assertEqual(extents, [(0x1010, 0x102b, "function", None, ((0x1020, 0x1028), (0x1028, 0x102b)))])

    def test_code_reached_by_the_preceding_mapped_function_extends_it(self):
        # mapped: test eax, eax; jne +1 | unmapped: ret; ret (branch target)
        text = b"\x85\xc0\x75\x01\xc3\xc3" + b"\xcc" * 10 + b"\xc3" * 16
        records = [{"address": 0x1000, "size": 4, "symbol": "_f", "ctype": ""}]
        self.assertEqual(self.extents(text, [(0x1000, 0x1004), (0x1010, 0x1020)], records), [
            (0x1004, 0x1006, "owner extension", (0x1000, "_f"), ())])

    def test_aligned_fallthrough_alone_is_not_an_extension(self):
        # mapped: call rel32 (may not return), 16 bytes; unmapped aligned function after it
        text = b"\x90" * 11 + b"\xe8\x00\x00\x00\x00" + b"\x33\xc0\xc3" + b"\xcc" * 13 + b"\xc3" * 16
        records = [{"address": 0x1000, "size": 16, "symbol": "_f", "ctype": ""}]
        self.assertEqual(self.extents(text, [(0x1000, 0x1010), (0x1020, 0x1030)], records), [
            (0x1010, 0x1013, "function", None, ())])


class MapSizeTests(unittest.TestCase):
    target = {"image_base": "0x400000", "image_size": "0x1000000", "text_va": "0x401000", "text_size": "0x1000"}

    def row(self, symbol, size):
        return {"symbol": symbol, "address": 0x500000, "size": size}

    def test_constant_name_fixes_the_size(self):
        from tools.lib import map_errors
        self.assertEqual(map_errors([self.row("??_C@_03KPANPEFB@?$FLX?$FN?$AA@", 4)], self.target), [])
        self.assertEqual(map_errors([self.row("??_C@_03KPANPEFB@?$FLX?$FN?$AA@", None)], self.target), [])
        self.assertEqual(len(map_errors([self.row("??_C@_03KPANPEFB@?$FLX?$FN?$AA@", 8)], self.target)), 1)
        self.assertEqual(len(map_errors([self.row("__real@3f800000", 8)], self.target)), 1)


class LocatorTests(unittest.TestCase):
    def test_the_pointer_in_front_of_a_table_counts_when_it_names_the_locator(self):
        records = [{"symbol": name, "address": address, "size": 4} for name, address in (
            ("??_7One@@6B@", 0x500010), ("??_R4One@@6B@", 0x500100), ("??_7Two@@6B@", 0x500020),
            ("??_R4Two@@6B@", 0x500200), ("??_7Three@@6B@", 0x500030))]
        words = {0x50000c: 0x500100, 0x50001c: 0x500104, 0x50002c: 0}
        self.assertEqual(unmapped.vftable_locators(records, lambda va, size: struct.pack("<I", words[va])),
                         [(0x50000c, 4)])


class NeighbourLayoutTests(unittest.TestCase):
    """Sections of one member stand one behind the other, unless the linker kept another member's copy."""

    def place(self, retail, places):
        body = bytearray(b"AAAABBBBCCCC")
        sections = [{"name": ".rdata", "characteristics": 0x40301040, "raw_size": 4, "raw_offset": 4 * i + 1,
                     "relocation_count": 0} for i in range(3)]
        obj = SimpleNamespace(sections=sections)
        symbols = [{"name": name, "section": i, "value": 0} for i, name in enumerate(("_a", "_b", "_c"), 1)]
        context = SimpleNamespace(records=[{"symbol": n, "address": a} for n, a in places.items()],
                                  read=lambda va, size: retail[va - 0x1000:va - 0x1000 + size])
        with patch.object(unmapped, "COFF_section_bytes", lambda obj, section: bytes(
                body[section["raw_offset"] - 1:section["raw_offset"] + 3])):
            return unmapped.library_neighbour_layout(context, [("lib", 1, obj, symbols)], {})

    def test_a_section_goes_behind_its_placed_neighbour_when_the_bytes_agree(self):
        self.assertEqual(self.place(b"AAAABBBBCCCC", {"_a": 0x1000}), {(0x1004, "_b"): 4, (0x1008, "_c"): 4})
        self.assertEqual(self.place(b"AAAAXXXXCCCC", {"_a": 0x1000}), {})

    def test_a_copy_kept_elsewhere_does_not_move_the_edge(self):
        retail = b"AAAACCCC" + bytes(0x100)
        self.assertEqual(self.place(retail, {"_a": 0x1000, "_b": 0x1080}), {(0x1004, "_c"): 4})


class StringScanTests(unittest.TestCase):
    def test_ascii_and_wide_terminators(self):
        self.assertEqual(unmapped._ascii_string(b"ab\0\0", 0), 3)
        self.assertIsNone(unmapped._ascii_string(b"\x01b\0", 0))
        self.assertEqual(unmapped._wide_string("ab\0".encode("utf-16-le"), 0), 6)
        self.assertIsNone(unmapped._wide_string(b"a\x01\0\0", 0))


if __name__ == "__main__":
    unittest.main()
