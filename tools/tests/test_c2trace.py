"""Read and print the compiler traces of c2trace.py from captured events (no Wine, no gdb)."""
import hashlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest import mock

from tools.matching import c2trace


def sym(kind, number, name=None, value=None):
    result = {"kind": kind, "id": number}
    if name is not None:
        result["name"] = name
    if value is not None:
        result["value"] = value
    return result


def insert(num, symbol, priority, tie, uses=2, benefit=4, allowed=("eax", "ecx", "edx", "ebx", "ebp", "esi", "edi")):
    return {"e": "insert", "num": num, "sym": symbol, "priority": priority, "tie": tie, "uses": uses,
            "benefit": benefit, "allowed": list(allowed)}


# Two passes: blocks and their costs, the list, the choices; a note between them belongs to pass 2.
EVENTS = [
    {"e": "function", "name": "_Demo"},
    {"e": "block", "pressure": 2, "weight": 1, "lines": [1, 2]},
    {"e": "cost", "num": 3, "cost": 2, "value": 4},
    {"e": "cost", "num": 4, "cost": 4, "value": 8},
    {"e": "block", "pressure": 3, "weight": 2, "lines": [4, 5, 6, 9]},
    {"e": "cost", "num": 3, "cost": 2, "value": 12},
    {"e": "idle", "num": 4, "value": 6},
    insert(3, sym(4, 1, "_count"), 16, 5, allowed=("ebx", "ebp", "esi", "edi")),
    insert(4, sym(5, 2, "_list"), 2, 9),
    insert(5, sym(13, 0, value="&_Table"), -4, 0),
    {"e": "choose", "num": 3, "reg": "esi", "prefs": {"ebx": 1500}},
    {"e": "note", "what": "no register: deferred", "num": 4, "sym": sym(5, 2, "_list"), "priority": 2,
     "uses": 2, "benefit": 4},
    {"e": "note", "what": "memory", "num": 7, "sym": sym(3, 0x40), "priority": 0, "uses": 1, "benefit": 0},
    {"e": "block", "pressure": 1, "weight": 1, "lines": [3]},
    {"e": "cost", "num": 8, "cost": 2, "value": 2},
    insert(8, sym(8, 0x21, "__real@3f800000"), 2, 1, allowed=("gf0", "gf1")),
    {"e": "choose", "num": 8, "reg": "gf0", "prefs": {}},
    {"e": "scratch", "id": 0x91, "op": 1, "line": 2, "how": "turn", "reg": "eax"},
    {"e": "scratch", "id": 0x92, "op": 1, "line": 2, "how": "scan", "reg": "gf0"},
]


class NameTests(unittest.TestCase):
    def test_symbols_are_named_as_in_the_source(self):
        self.assertEqual(c2trace.describe(sym(4, 1, "_count")), "count")
        self.assertEqual(c2trace.describe(sym(7, 0x21, "_Player+0x18")), "Player+0x18")
        self.assertEqual(c2trace.describe(sym(8, 0x21, "__real@3f800000")), "1.0f")
        self.assertEqual(c2trace.describe(sym(8, 0x22, "__real@3fd0000000000000")), "0.25")
        self.assertEqual(c2trace.describe(sym(13, 0, value="&_Table")), "&Table")
        self.assertEqual(c2trace.describe(sym(13, 0, value="-1")), "const -1")
        self.assertEqual(c2trace.describe(sym(3, 0x6aa)), "temporary #6aa")
        self.assertEqual(c2trace.describe(sym(3, 0x49, value="(fighter + 212)")), "temporary #49 = (fighter + 212)")
        self.assertEqual(c2trace.describe(sym(4, 0x1d)), "unnamed local #1d")
        self.assertEqual(c2trace.describe(sym(7, 0x30)), "global #30")

    def test_line_ranges_count_from_the_first_line_of_the_function(self):
        self.assertEqual(c2trace.line_text([1, 2, 4, 3, 9], 100), "100-103,108")
        self.assertEqual(c2trace.line_text([], 100), "-")
        self.assertEqual(c2trace.line_text([1, 3, 5, 7, 9], 100, most=2), "100,102,... 108")

    def test_the_base_line_comes_from_the_listing(self):
        listing = "_Demo\tPROC\n\n; 644  : int Demo(void) {\n\n  00000\t53\t\t push\t ebx\n_Demo\tENDP\n"
        self.assertEqual(c2trace.function_base(listing, "_Demo"), 644)
        self.assertEqual(c2trace.function_base(listing, "_Other"), 0)


class RegisterTests(unittest.TestCase):
    def setUp(self):
        self.passes = c2trace.split_passes(EVENTS)

    def test_passes_blocks_and_late_notes(self):
        self.assertEqual(len(self.passes), 2)
        first, second = self.passes
        self.assertEqual(list(first["candidates"]), [3, 4, 5])
        self.assertEqual(first["candidates"][3]["blocks"], {0: 4, 1: 12})
        self.assertEqual(first["candidates"][4]["blocks"], {0: 8, 1: -6})
        self.assertEqual(first["candidates"][4]["notes"], ["no register: deferred"])
        self.assertEqual(sorted(second["candidates"]), [7, 8])
        self.assertFalse(second["candidates"][7]["listed"])
        self.assertEqual(second["candidates"][7]["notes"], ["memory"])

    def test_rows_in_allocation_order_with_register_and_reason(self):
        out = io.StringIO()
        c2trace.print_registers(self.passes, 100, out)
        text = out.getvalue()
        rows = [line.split() for line in text.splitlines() if line.startswith("  ") and "#" in line]
        self.assertEqual([row[0] for row in rows[:3]], ["count", "list", "&Table"])
        self.assertIn("allowed ebx ebp esi edi; preference ebx+1500", text)
        self.assertIn("none      no register: deferred", text)
        self.assertIn("pass 2 (float): 1 blocks, 1 candidates on the list, 1 left in memory before ordering "
                      "(--all lists them)", text)
        self.assertNotIn("temporary #40", text)
        out = io.StringIO()
        c2trace.print_registers(self.passes, 100, out, everything=True)
        self.assertIn("temporary #40", out.getvalue())

    def test_ties_go_by_tie_field_then_the_later_candidate(self):
        rows = [{"num": 1, "listed": True, "priority": 5, "tie": 3}, {"num": 2, "listed": True, "priority": 5,
                "tie": 3}, {"num": 3, "listed": True, "priority": 5, "tie": 4}, {"num": 4, "listed": False}]
        self.assertEqual([r["num"] for r in c2trace.allocation_order(rows)], [3, 2, 1, 4])

    def test_compare_shows_each_block_and_the_running_difference(self):
        out = io.StringIO()
        c2trace.compare(self.passes, 100, "count", "list", out=out)
        lines = out.getvalue().splitlines()
        self.assertIn("A = count (#3) priority 16 -> esi; B = list (#4) priority 2 -> none; A - B = 14", lines[0])
        self.assertEqual(lines[2].split(), ["0", "100-101", "2", "1", "4", "+4", "+8", "-4", "-4"])
        self.assertEqual(lines[3].split(), ["1", "103-105,108", "3", "2", "12", "+12", "live", "-6", "+18", "+14"])
        out = io.StringIO()
        c2trace.compare(self.passes, 100, "#3", "#5", out=out)
        self.assertIn("B = &Table (#5)", out.getvalue())

    def test_compare_refuses_unknown_and_ambiguous_names(self):
        with self.assertRaisesRegex(c2trace.TraceError, "nothing: no candidate"):
            c2trace.compare(self.passes, 100, "count", "nothing", out=io.StringIO())
        twice = EVENTS[:9] + [insert(6, sym(4, 1, "_count"), 1, 1)] + EVENTS[9:]
        with self.assertRaisesRegex(c2trace.TraceError, "count has 2 candidates .* #3 #6; name one"):
            c2trace.compare(c2trace.split_passes(twice), 100, "count", "list", out=io.StringIO())

    def test_scratch_lists_integer_temporaries_only(self):
        out = io.StringIO()
        c2trace.print_scratch(EVENTS, 100, out)
        self.assertIn("101   #91        turn  eax", out.getvalue())
        self.assertNotIn("#92", out.getvalue())


LISTING = """\
_TEXT\tSEGMENT
_frame_flag$ = -12\t\t\t\t\t; size = 4
tv1804 = -8\t\t\t\t\t\t; size = 4
_music_volume$ = -8\t\t\t\t\t; size = 4
_alpha$2048 = -4\t\t\t\t\t; size = 4
_argc$ = 8\t\t\t\t\t\t; size = 4
_NuMain\tPROC\t\t\t\t\t\t; COMDAT
"""

ELEMENTS = {"e": "elements", "list": [
    {"kind": 4, "id": 8, "name": "_frame_flag", "size": 4, "count": 4, "address_taken": False},
    {"kind": 4, "id": 11, "name": "_music_volume", "size": 4, "count": 3, "address_taken": False},
    {"kind": 5, "id": 2, "name": "_argc", "size": 4, "count": 2, "address_taken": True},
    {"kind": 3, "id": 1804, "name": None, "size": 4, "count": 2, "address_taken": False},
    {"kind": 4, "id": 9, "name": "_alpha", "size": 4, "count": 2, "address_taken": False},
    {"kind": 4, "id": 12, "name": "_unused", "size": 4, "count": 1, "address_taken": False},
]}


class SlotTests(unittest.TestCase):
    def test_listing_table_of_the_function(self):
        self.assertEqual(c2trace.listing_slots(LISTING, "_NuMain"),
                         [("_frame_flag$", -12, 4), ("tv1804", -8, 4), ("_music_volume$", -8, 4),
                          ("_alpha$2048", -4, 4), ("_argc$", 8, 4)])
        self.assertEqual(c2trace.listing_slots(LISTING, "_Other"), [])

    def test_slots_grouped_by_offset_with_counts_and_sort_position(self):
        out = io.StringIO()
        c2trace.print_slots([ELEMENTS], LISTING, "_NuMain", out)
        lines = out.getvalue().splitlines()
        self.assertEqual(lines[1].split(), ["-12", "frame_flag", "4", "local", "4", "1"])
        self.assertEqual(lines[2], "")
        self.assertEqual(lines[3].split(), ["-8", "music_volume", "4", "local", "3", "2"])
        self.assertEqual(lines[4].split(), ["-8", "tv1804", "4", "temporary", "2", "4"])
        self.assertEqual(lines[6].split(), ["-4", "alpha$2048", "4", "local", "2", "5"])
        self.assertEqual(lines[8].split(), ["+8", "argc", "4", "parameter", "2", "3", "address", "taken"])
        self.assertEqual(lines[10].split(), ["-", "unused", "4", "local", "1", "6"])


OPERANDS = [
    {"e": "phase", "name": "initial optimisation"},
    {"e": "compare", "a": "cvt b", "b": "cvt a", "ka": 0x2003D, "kb": 0x2005D,
     "syms": [[5, 1, "_b"], [5, 2, "_a"]]},
    {"e": "compare", "a": "cvt b", "b": "cvt a", "ka": 0x2003D, "kb": 0x2005D, "syms": []},
    {"e": "compare", "a": "fighter", "b": "212", "ka": 0x10060, "kb": 0xD4, "syms": [[4, 3, "_fighter"]]},
    {"e": "phase", "name": "after global optimisation"},
    {"e": "compare", "a": "tmp#441", "b": "tmp#441", "ka": 0x11040, "kb": 0x11040,
     "syms": [[3, 0x441, "cvt a"], [7, 0x20, "_G"]]},
]


class OperandTests(unittest.TestCase):
    def test_pairs_once_per_phase_larger_key_first(self):
        out = io.StringIO()
        c2trace.print_operands(OPERANDS, out)
        text = out.getvalue()
        self.assertIn("parameter  #1      b", text)
        self.assertIn("global     #20     G", text)
        self.assertIn("temporary  #441    = cvt a", text)
        self.assertLess(text.index("#20"), text.index("#441"))
        self.assertIn("phase: initial optimisation, 2 comparisons, 1 against a constant not shown", text)
        row = [line for line in text.splitlines() if line.startswith("  cvt a")][0]
        self.assertEqual(row.split(), ["cvt", "a", "0x2005d", ">", "cvt", "b", "0x2003d", "x2"])
        self.assertIn("phase: after global optimisation (decides the code), 1 comparisons", text)
        self.assertIn("tmp#441  0x11040  =  tmp#441  0x11040", text)
        self.assertNotIn("212", text)
        out = io.StringIO()
        c2trace.print_operands(OPERANDS, out, constants=True)
        self.assertIn("fighter  0x10060  >  212", out.getvalue())


class SetupTests(unittest.TestCase):
    def test_wine_loader_must_be_a_32_bit_elf(self):
        with tempfile.TemporaryDirectory() as directory:
            script, loader = Path(directory, "wine"), Path(directory, "wine32")
            script.write_text("#!/bin/sh\n")
            loader.write_bytes(b"\x7fELF\x01rest")
            with mock.patch.object(c2trace, "WINE_LOADERS", (str(loader),)):
                self.assertEqual(c2trace.wine_loader(str(script)), str(loader))
            with mock.patch.object(c2trace, "WINE_LOADERS", ()):
                with self.assertRaisesRegex(c2trace.TraceError, "no 32-bit Wine loader"):
                    c2trace.wine_loader(str(script))

    def test_scratch_copy_is_patched_only_from_the_pinned_dll(self):
        with tempfile.TemporaryDirectory() as directory:
            compiler, out = Path(directory, "bin"), Path(directory, "c2trace")
            compiler.mkdir()
            dll = bytearray(c2trace.PATCH_OFFSET + 16)
            dll[c2trace.PATCH_OFFSET] = 0x51
            (compiler / "c2.dll").write_bytes(dll)
            (compiler / "cl.exe").write_bytes(b"cl")
            pin = {"files": {"c2.dll": hashlib.sha256(dll).hexdigest()}}
            with mock.patch.object(c2trace, "OUT", out), \
                    mock.patch.object(c2trace, "toolchain_pin", return_value=(pin, None)):
                target = c2trace.scratch_compiler(compiler)
                patched = (target / "c2.dll").read_bytes()
                self.assertEqual(patched[c2trace.PATCH_OFFSET], 0xCC)
                self.assertEqual((target / "cl.exe").read_bytes(), b"cl")
                self.assertEqual((compiler / "c2.dll").read_bytes(), dll)
                pin["files"]["c2.dll"] = "0" * 64
                with self.assertRaisesRegex(c2trace.TraceError, "not the pinned c2.dll"):
                    c2trace.scratch_compiler(compiler)

    def test_missing_gdb_is_one_clear_error(self):
        with mock.patch.object(c2trace.shutil, "which", return_value=None):
            with self.assertRaisesRegex(c2trace.TraceError, "gdb is required"):
                c2trace.trace("slots", "src/batman.cpp", "_NuMain")


if __name__ == "__main__":
    unittest.main()
