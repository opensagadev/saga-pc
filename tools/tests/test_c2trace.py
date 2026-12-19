"""Read and print the compiler traces of c2trace.py from captured events (no Wine, no gdb)."""
import hashlib
import io
import json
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


# Captured trace text (event lines as c2trace_gdb.py writes them, cut down): a float class with one
# candidate, then the integer class. Its first round lists count, list, total and &Table; count takes
# esi, which list was allowed too, and list is split around it. The split round inserts list's piece
# #9 into the same list; the choice of total that follows belongs to the first round's row.
TRACE = r"""
{"e": "function", "name": "_Demo"}
{"e": "round", "kind": "first", "cls": 1}
{"e": "block", "pressure": 1, "weight": 1, "lines": [3]}
{"e": "cost", "num": 8, "cost": 2, "value": 2}
{"e": "insert", "num": 8, "sym": {"kind": 8, "id": 33, "name": "__real@3f800000"}, "priority": 2, "tie": 1, "uses": 2, "benefit": 4, "allowed": ["gf0", "gf1"]}
{"e": "choose", "num": 8, "reg": "gf0", "prefs": {}}
{"e": "round", "kind": "first", "cls": 0}
{"e": "block", "pressure": 2, "weight": 1, "lines": [1, 2]}
{"e": "cost", "num": 3, "cost": 2, "value": 4}
{"e": "cost", "num": 4, "cost": 4, "value": 8}
{"e": "cost", "num": 5, "cost": 0, "value": 0}
{"e": "block", "pressure": 3, "weight": 2, "lines": [4, 5, 6, 9]}
{"e": "cost", "num": 3, "cost": 2, "value": 12}
{"e": "idle", "num": 4, "value": 6}
{"e": "cost", "num": 5, "cost": 0, "value": 0}
{"e": "benefit", "num": 5, "what": "load", "value": -1, "weight": 1, "line": 2, "memory": false}
{"e": "benefit", "num": 5, "what": "use", "value": 1, "weight": 2, "line": 4, "memory": true}
{"e": "benefit", "num": 5, "what": "use", "value": 0, "weight": 2, "line": 5, "memory": false}
{"e": "note", "what": "memory", "num": 7, "sym": {"kind": 3, "id": 64}, "priority": 0, "uses": 1, "benefit": 0}
{"e": "insert", "num": 3, "sym": {"kind": 4, "id": 1, "name": "_count"}, "priority": 16, "tie": 5, "uses": 2, "benefit": 4, "allowed": ["ebx", "ebp", "esi", "edi"]}
{"e": "insert", "num": 4, "sym": {"kind": 5, "id": 2, "name": "_list"}, "priority": 2, "tie": 9, "uses": 2, "benefit": 4, "allowed": ["eax", "ecx", "edx", "ebx", "ebp", "esi", "edi"]}
{"e": "insert", "num": 6, "sym": {"kind": 4, "id": 3, "name": "_total"}, "priority": 1, "tie": 2, "uses": 2, "benefit": 4, "allowed": ["eax", "ecx", "edx", "ebx", "ebp", "esi", "edi"]}
{"e": "insert", "num": 5, "sym": {"kind": 13, "id": 0, "value": "&_Table"}, "priority": -4, "tie": 0, "uses": 3, "benefit": 0, "allowed": ["eax", "ecx", "edx", "ebx", "ebp", "esi", "edi"]}
{"e": "choose", "num": 3, "reg": "esi", "prefs": {"ebx": 1500}}
{"e": "taken", "num": 4, "reg": "esi"}
{"e": "cut", "num": 4}
{"e": "note", "what": "no register: split", "num": 4, "sym": {"kind": 5, "id": 2, "name": "_list"}, "priority": 2, "uses": 2, "benefit": 4}
{"e": "round", "kind": "split", "cls": 0}
{"e": "block", "pressure": 1, "weight": 1, "lines": [7, 8]}
{"e": "cost", "num": 9, "cost": 2, "value": 2}
{"e": "insert", "num": 9, "sym": {"kind": 5, "id": 2, "name": "_list"}, "priority": 2, "tie": 9, "uses": 1, "benefit": 2, "allowed": ["eax", "ecx", "edx", "ebx", "ebp", "esi", "edi"]}
{"e": "choose", "num": 9, "reg": "ebx", "prefs": {}}
{"e": "choose", "num": 6, "reg": "edi", "prefs": {}}
{"e": "note", "what": "benefit 0 not above 0", "num": 5, "sym": {"kind": 13, "id": 0, "value": "&_Table"}, "priority": -4, "uses": 3, "benefit": 0}
{"e": "note", "what": "no register: deferred", "num": 5, "sym": {"kind": 13, "id": 0, "value": "&_Table"}, "priority": -4, "uses": 3, "benefit": 0}
{"e": "insert", "num": 5, "sym": {"kind": 13, "id": 0, "value": "&_Table"}, "priority": -4, "tie": 0, "uses": 3, "benefit": 0, "allowed": ["eax", "ecx", "edx", "ebx", "ebp", "esi", "edi"]}
{"e": "scratch", "id": 147, "op": 1, "line": 6, "how": "turn", "reg": "ecx", "holds": "[list + 4]"}
{"e": "scratch", "id": 145, "op": 1, "line": 2, "how": "turn", "reg": "eax", "holds": "count"}
{"e": "scratch", "id": 146, "op": 1, "line": 2, "how": "hint", "reg": "edx", "holds": "(count + 1)"}
{"e": "scratch", "id": 148, "op": 1, "line": 2, "how": "scan", "reg": "gf0"}
"""
EVENTS = [json.loads(line) for line in TRACE.splitlines() if line]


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
        self.assertEqual(c2trace.span_text([4, 0, 9], 100), "103-108")

    def test_line_one_is_the_opening_brace(self):
        listing = "_Demo\tPROC\n\n; 646  :     return a + b;\n\n  00000\t8b 44 24 04\t mov\t eax, 4\n_Demo\tENDP\n"
        source = "\n" * 642 + "int Demo(int a,\n         int b)\n{\n    return a + b;\n}\n"
        self.assertEqual(c2trace.function_base(listing, "_Demo", source), 645)
        self.assertEqual(c2trace.function_base(listing, "_Demo"), 646)
        self.assertEqual(c2trace.function_base(listing, "_Other", source), 0)


class RegisterTests(unittest.TestCase):
    def setUp(self):
        self.passes = c2trace.split_passes(EVENTS)

    def printed(self, **options):
        out = io.StringIO()
        c2trace.print_registers(self.passes, 100, out, **options)
        return out.getvalue()

    def test_rounds_are_passes_with_their_kind(self):
        self.assertEqual([(e["number"], e["kind"], e["cls"], e["first"]) for e in self.passes],
                         [(1, "first", 1, 1), (2, "first", 0, 2), (3, "split", 0, 2)])
        first = self.passes[1]
        self.assertEqual(list(first["candidates"]), [7, 3, 4, 6, 5])
        self.assertEqual(first["candidates"][3]["blocks"], {0: 4, 1: 12})
        self.assertEqual(first["candidates"][4]["blocks"], {0: 8, 1: -6})
        self.assertFalse(first["candidates"][7]["listed"])
        text = self.printed()
        self.assertIn("pass 1 (float class 1, first allocation): 1 blocks, lines 102", text)
        self.assertIn("pass 2 (integer class 0, first allocation): 2 blocks, lines 100-108, 4 candidates on the "
                      "list, 1 left in memory before ordering (--all lists them)", text)
        self.assertIn("pass 3 (integer class 0, retry after splitting (same list as pass 2)): 1 blocks, "
                      "lines 106-107", text)

    def test_a_choice_in_a_retry_round_reaches_the_earlier_candidate(self):
        total = self.passes[1]["candidates"][6]
        self.assertEqual(total["reg"], "edi")
        self.assertEqual(self.passes[2]["candidates"][9]["reg"], "ebx")
        self.assertNotIn(6, self.passes[2]["candidates"])

    def test_rows_in_allocation_order_with_register_and_reason(self):
        text = self.printed()
        rows = [line.split() for line in text.splitlines() if line.startswith("  ") and "#" in line]
        self.assertEqual([row[0] for row in rows[1:5]], ["count", "list", "total", "&Table"])
        self.assertIn("allowed ebx ebp esi edi; preference ebx+1500", text)
        listed = [line for line in text.splitlines() if line.startswith("  list ")][0]
        self.assertIn("split     split around count; no register: split; lost esi to count", listed)
        table_ = [line for line in text.splitlines() if line.startswith("  &Table ")][0]
        self.assertIn("none      benefit 0 not above 0; no register: deferred; put back on the list", table_)
        self.assertNotIn("temporary #40", text)
        self.assertIn("temporary #40", self.printed(everything=True))

    def test_benefit_of_a_constant_by_use(self):
        text = self.printed()
        self.assertIn("&Table #5: benefit 0 = -1 (load: 101) +1 (memory w2: 103) 0 x1 (1 register, 0 memory "
                      "operand)", text)
        row = dict(self.passes[1]["candidates"][5], benefit=2)
        self.assertTrue(c2trace.benefit_text(row, 100).endswith("+2 counted elsewhere"))

    def test_constants_that_got_a_register(self):
        out = io.StringIO()
        c2trace.print_held_constants(self.passes, 100, out)
        self.assertIn("no constant or address got a register", out.getvalue())
        self.passes[1]["candidates"][5]["reg"] = "ebx"
        out = io.StringIO()
        c2trace.print_held_constants(self.passes, 100, out)
        self.assertEqual(out.getvalue().splitlines()[2].split(), ["&Table", "#5", "2", "ebx", "101,103-104"])

    def test_ties_go_by_tie_field_then_the_later_candidate(self):
        rows = [{"num": 1, "listed": True, "priority": 5, "tie": 3}, {"num": 2, "listed": True, "priority": 5,
                "tie": 3}, {"num": 3, "listed": True, "priority": 5, "tie": 4}, {"num": 4, "listed": False}]
        self.assertEqual([r["num"] for r in c2trace.allocation_order(rows)], [3, 2, 1, 4])

    def test_compare_shows_each_block_and_the_running_difference(self):
        out = io.StringIO()
        c2trace.compare(self.passes, 100, "count", "list", out=out)
        lines = out.getvalue().splitlines()
        self.assertIn("A = count (#3) priority 16 -> esi; B = list (#4) priority 2 -> split; A - B = 14", lines[0])
        self.assertEqual(lines[2].split(), ["0", "100-101", "2", "1", "4", "+4", "+8", "-4", "-4"])
        self.assertEqual(lines[3].split(), ["1", "103-105,108", "3", "2", "12", "+12", "live", "-6", "+18", "+14"])
        out = io.StringIO()
        c2trace.compare(self.passes, 100, "#3", "#5", out=out)
        self.assertEqual(len(out.getvalue().splitlines()), 7)
        out = io.StringIO()
        c2trace.compare(self.passes, 100, "#3", "#5", out=out, all_blocks=True)
        self.assertIn("B = &Table (#5)", out.getvalue())
        self.assertEqual(out.getvalue().splitlines()[2].split()[5:7], ["+4", "+0"])

    def test_compare_refuses_unknown_and_ambiguous_names(self):
        with self.assertRaisesRegex(c2trace.TraceError, "nothing: no candidate"):
            c2trace.compare(self.passes, 100, "count", "nothing", out=io.StringIO())
        twice = EVENTS[:20] + [{**EVENTS[19], "num": 10}] + EVENTS[20:]
        with self.assertRaisesRegex(c2trace.TraceError, "count has 2 candidates .* #3 #a; name one"):
            c2trace.compare(c2trace.split_passes(twice), 100, "count", "list", out=io.StringIO())

    def test_scratch_in_code_order_with_turns(self):
        out = io.StringIO()
        c2trace.print_scratch(EVENTS, 100, out)
        rows = [line.split() for line in out.getvalue().splitlines()[3:]]
        self.assertEqual(rows, [["101", "#91", "count", "turn", "2", "eax"],
                                ["101", "#92", "(count", "+", "1)", "hint", "edx"],
                                ["105", "#93", "[list", "+", "4]", "turn", "1", "ecx"]])


LISTING = """\
_TEXT\tSEGMENT
_frame_flag$ = -12\t\t\t\t\t; size = 4
tv1804 = -8\t\t\t\t\t\t; size = 4
_music_volume$ = -8\t\t\t\t\t; size = 4
_alpha$2048 = -4\t\t\t\t\t; size = 4
_argc$ = 8\t\t\t\t\t\t; size = 4
_NuMain\tPROC\t\t\t\t\t\t; COMDAT

; 12   :     frame_flag = 0;

  00000\tc7 44 24 04 00\t mov\t DWORD PTR _frame_flag$[esp+12], 0

; 15   :     alpha = music_volume;

  00008\t8b 44 24 08\t mov\t eax, DWORD PTR _music_volume$[esp+12]
  0000c\t89 44 24 0c\t mov\t DWORD PTR _alpha$2048[esp+12], eax
  00010\t89 44 24 0c\t mov\t DWORD PTR _frame_flag$[esp+12], eax
_NuMain\tENDP
"""

ELEMENTS = {"e": "elements", "list": [
    {"kind": 4, "id": 8, "name": "_frame_flag", "size": 4, "count": 4, "address_taken": False, "bit": 0},
    {"kind": 4, "id": 11, "name": "_music_volume", "size": 4, "count": 3, "address_taken": False, "bit": 1},
    {"kind": 5, "id": 2, "name": "_argc", "size": 4, "count": 2, "address_taken": True, "bit": 2},
    {"kind": 3, "id": 1804, "name": None, "size": 4, "count": 2, "address_taken": False, "bit": 3},
    {"kind": 4, "id": 9, "name": "_alpha", "size": 4, "count": 2, "address_taken": False, "bit": 4, "uid": 2048},
    {"kind": 4, "id": 12, "name": "_unused", "size": 4, "count": 1, "address_taken": False, "bit": 5},
]}
SLOT_EVENTS = [
    ELEMENTS,
    {"e": "place", "bit": 0, "tried": [], "joined": None, "new": 1},
    {"e": "place", "bit": 1, "tried": [[1, "overlap", [0]]], "joined": None, "new": 2},
    {"e": "place", "bit": 3, "tried": [], "joined": 2, "new": None},
    {"e": "place", "bit": 4, "tried": [[2, "size"], [1, "overlap", [0, 5, 3]]], "joined": None, "new": 3},
    {"e": "place", "bit": 5, "tried": [], "joined": 1, "new": None},
    {"e": "sort", "when": "before", "slots": [{"members": [2]}, {"members": [0, 5]}, {"members": [1, 3]},
                                              {"members": [4]}]},
    {"e": "sort", "when": "after", "slots": [{"members": [1, 3]}, {"members": [0, 5]}, {"members": [2]},
                                             {"members": [4]}]},
]


class SlotTests(unittest.TestCase):
    def test_listing_table_and_references_of_the_function(self):
        self.assertEqual(c2trace.listing_slots(LISTING, "_NuMain"),
                         [("_frame_flag$", -12, 4), ("tv1804", -8, 4), ("_music_volume$", -8, 4),
                          ("_alpha$2048", -4, 4), ("_argc$", 8, 4)])
        self.assertEqual(c2trace.listing_slots(LISTING, "_Other"), [])
        self.assertEqual(c2trace.listing_references(LISTING, "_NuMain"),
                         {"_frame_flag$": [12, 15], "_music_volume$": [15], "_alpha$2048": [15]})

    def test_block_locals_keep_their_number(self):
        names = {"_alpha$2048", "_frame_flag$"}
        self.assertEqual(c2trace.element_name(ELEMENTS["list"][4], names), "_alpha$2048")
        self.assertEqual(c2trace.element_name(ELEMENTS["list"][0], names), "_frame_flag$")
        self.assertEqual(c2trace.element_name(ELEMENTS["list"][3], names), "tv1804")

    def test_history_of_each_value(self):
        out = io.StringIO()
        c2trace.print_slots(SLOT_EVENTS, LISTING, "_NuMain", out)
        lines = out.getvalue().splitlines()
        self.assertEqual(lines[4].split(), ["argc", "4", "2", "slot", "0", "(parameter)"])
        self.assertEqual(lines[5].split(), ["frame_flag", "12-15", "4", "4", "-", "new", "slot", "1"])
        self.assertEqual(lines[6].split(), ["music_volume", "15", "4", "3", "1:", "overlaps", "frame_flag",
                                            "new", "slot", "2"])
        self.assertEqual(lines[7].split(), ["tv1804", "-", "4", "2", "-", "slot", "2", "(with", "music_volume)"])
        self.assertEqual(lines[8].split(), ["alpha$2048", "15", "4", "2", "2:", "size;", "1:", "overlaps",
                                            "frame_flag,", "unused", "...", "new", "slot", "3"])

    def test_final_slots_and_the_sort(self):
        out = io.StringIO()
        c2trace.print_slots(SLOT_EVENTS, LISTING, "_NuMain", out)
        text = out.getvalue()
        lines = text.splitlines()
        start = lines.index("") + 1
        self.assertEqual(lines[start + 1].split(), ["-12", "frame_flag", "4", "local", "4", "1", "1", "12-15"])
        self.assertEqual(lines[start + 3].split(), ["-8", "music_volume", "4", "local", "3", "2", "0", "15"])
        self.assertEqual(lines[start + 4].split(), ["-8", "tv1804", "4", "temporary", "2", "4", "0", "-"])
        self.assertIn("+8      argc             4  parameter     2      3     2  -      address taken", text)
        self.assertNotIn("address taken", text.split("+8")[0])
        self.assertIn("slot before -> after: 0->2 1->1 2->0 3->3", text)


def assemble(*parts):
    return b"".join(bytes.fromhex(part) for part in parts)


# sub esp,8; mov eax,[esp+4]; push eax; call F; add esp,4 (cdecl) | call G@4 (pops); mov [esp],ecx;
# add esp,8; ret
VA = 0x401000


def body(call_target_name):
    call = "e8" + (0x402000 - (VA + 13)).to_bytes(4, "little").hex()
    cleanup = "83c404" if call_target_name == "_F" else "90" * 3
    return assemble("83ec08", "8b442404", "50", call, cleanup, "890c24", "83c408", "c3")


@unittest.skipUnless(c2trace.fingerprint.diffclass.available(), "capstone is not installed")
class RetailFrameTests(unittest.TestCase):
    def test_esp_is_followed_through_pushes_and_calls(self):
        for name in ("_F", "_G@4"):
            found, notes = c2trace.stack_operands(body(name), VA, {0x402000: name}.get)
            self.assertEqual([(a - VA, offset, size) for a, offset, size in found], [(3, -4, 4), (16, -8, 4)])
            self.assertEqual(notes, [])

    def test_callers_and_callees_that_pop(self):
        self.assertEqual(c2trace.callee_pops("_GetTickCount@0"), 0)
        self.assertEqual(c2trace.callee_pops("_Sleep@4"), 4)
        self.assertEqual(c2trace.callee_pops("_printf"), 0)
        self.assertEqual(c2trace.callee_pops("?Draw@@YAXH@Z"), 0)
        self.assertIsNone(c2trace.callee_pops("?Draw@Menu@@QAEXH@Z"))
        self.assertIsNone(c2trace.callee_pops(None))

    def test_frames_side_by_side(self):
        slots = [("_a$", -8, 4), ("_b$", -4, 4)]
        ours = [(VA + 3, -4, 4), (VA + 16, -8, 4), (VA + 19, -8, 4)]
        self.assertEqual(c2trace.listing_shift(ours, VA, {3: ["_b$"], 16: ["_a$"]}, slots), (0, 2, 2))
        self.assertEqual(c2trace.listing_shift(ours, VA, {3: ["_b$"]}, [("_b$", 12, 4)]), (16, 1, 1))
        rows = c2trace.frame_rows(ours, [(VA + 3, -4, 4), (VA + 9, -6, 2)], slots, 0)
        self.assertEqual(rows, [("-8", "4", "a", 2, "-", "no counterpart in retail"),
                                ("-6", "2", "a+2", "-", 1, "retail only"),
                                ("-4", "4", "b", 1, 1, "")])

    def test_missing_retail_executable_is_one_clear_error(self):
        record = {"symbol": "_NuMain", "address": VA, "size": 16}
        with mock.patch.object(c2trace, "load_symbols", return_value=[record]), \
                mock.patch.object(c2trace.whyline, "find_record", return_value=record), \
                mock.patch("tools.lib.retail", side_effect=ValueError("Place your own retail executable")):
            with self.assertRaisesRegex(c2trace.TraceError, "no retail frame: Place your own"):
                c2trace.print_retail_frame("_NuMain", Path("nothing.obj"), LISTING, io.StringIO())


OPERANDS = [
    {"e": "phase", "name": "initial optimisation", "symbols": [[5, 1, "_b"], [5, 2, "_a"], [4, 3, "_fighter"]]},
    {"e": "compare", "a": "cvt b", "b": "cvt a", "ka": 0x2003D, "kb": 0x2005D,
     "syms": [[5, 1, "_b"], [5, 2, "_a"]], "line": 3},
    {"e": "compare", "a": "cvt b", "b": "cvt a", "ka": 0x2003D, "kb": 0x2005D, "syms": [], "line": 3},
    {"e": "compare", "a": "fighter", "b": "212", "ka": 0x10060, "kb": 0xD4, "syms": [[4, 3, "_fighter"]]},
    {"e": "phase", "name": "after global optimisation", "symbols": [[7, 0x20, "_G"]]},
    {"e": "compare", "a": "tmp#441", "b": "tmp#442", "ka": 0x11040, "kb": 0x11040,
     "syms": [[3, 0x441, "(a + 4)"], [3, 0x442, "?"], [7, 0x20, "_G"]]},
    {"e": "compare", "a": "tmp#442", "b": "G", "ka": 0x11040, "kb": 0x10400, "syms": [], "line": 5},
]


class OperandTests(unittest.TestCase):
    def test_numbering_lines_and_table_entries(self):
        out = io.StringIO()
        c2trace.print_operands(OPERANDS, out, base=100)
        text = out.getvalue()
        self.assertIn("parameter  #1      b        0x10020", text)
        self.assertIn("local      #3      fighter  0x10060", text)
        self.assertIn("global     #20     G        0x10400", text)
        self.assertIn("phase: initial optimisation, 2 comparisons, 1 against a constant not shown", text)
        row = [line for line in text.splitlines() if line.startswith("  102")][0]
        self.assertEqual(row.split(), ["102", "cvt", "a", "0x2005d", ">", "cvt", "b", "0x2003d", "x2"])
        self.assertIn("phase: after global optimisation (decides the code), 2 comparisons", text)
        self.assertIn("  -     tmp#441  0x11040  =  tmp#442  0x11040", text)
        self.assertIn("tmp#441      1  (a + 4)         -", text)
        self.assertIn("tmp#442      2  not observable  104", text)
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
