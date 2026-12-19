"""Structural differences of a function that register allocation and instruction order cannot change."""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest

from tools import diffclass
from tools.matching import fingerprint

VA = 0x401000
CALL_A = b"\xe8\xfb\x0f\x00\x00\xc3"                          # call 0x402000; ret
CALL_B = b"\xe8\xfb\x1f\x00\x00\xc3"                          # call 0x403000; ret
TAIL = b"\x85\xc0\x74\x05\xe9\xf7\x0f\x00\x00\xeb\x00\xc3"     # test; je; jmp 0x402000; jmp short (inside); ret
BRANCH = b"\x85\xc0\x74\x01\xc3\xc3"                          # test; je; ret; ret
FIELD_TWICE = b"\x0f\xb7\x41\x58\x0f\xb7\x51\x58\xc3"          # movzx eax/edx, word ptr [ecx+0x58] twice
FIELD_ONCE = b"\x0f\xb7\x41\x58\x89\xc2\xc3"                  # movzx eax, word ptr [ecx+0x58]; mov edx, eax
STORES = (b"\xd9\x59\x08"                                     # fstp dword ptr [ecx+8]
          b"\x89\x46\xfc"                                     # mov [esi-4], eax
          b"\x8d\x41\x10"                                     # lea eax, [ecx+0x10]
          b"\xa1\x04\x00\x80\x00\xc3")                        # mov eax, [0x800004]
LOADS = (b"\xd9\x41\x08"                                      # fld dword ptr [ecx+8]
         b"\x89\x46\xfc"
         b"\xa1\x04\x00\x80\x00"
         b"\xa3\x04\x00\x80\x00\xc3")                         # mov [0x800004], eax
FRAME_30 = b"\x56\x83\xec\x30\x89\xce\x56\xe8\xf4\x0f\x00\x00\x83\xc4\x30\x5e\xc3"  # push esi; sub esp, 0x30; ...
FRAME_18 = b"\x57\x83\xec\x18\x89\xcf\x57\xe8\xf4\x0f\x00\x00\x83\xc4\x18\x5f\xc3"  # push edi; sub esp, 0x18; ...
XOR = b"\x31\xc0\xc3"                                         # xor eax, eax
MOV = b"\xb8\x00\x00\x00\x00\xc3"                             # mov eax, 0
ORDER_1 = b"\x8b\x01\x8b\x51\x04\xc3"                         # mov eax, [ecx]; mov edx, [ecx+4]
ORDER_2 = b"\x8b\x51\x04\x8b\x01\xc3"                         # the same, swapped
INDIRECT_10 = b"\xff\x50\x10\xff\xd0\xc3"                     # call [eax+0x10]; call eax
INDIRECT_14 = b"\xff\x50\x14\xff\xd0\xc3"                     # call [eax+0x14]; call eax
SWITCH = (b"\x8b\x44\x24\x04\x83\xf8\x02\x77\x13"             # mov eax, [esp+4]; cmp eax, 2; ja default
          b"\xff\x24\x85\x20\x10\x40\x00"                     # jmp [eax*4+table]
          b"\xb8\x01\x00\x00\x00\xc3\xb8\x02\x00\x00\x00\xc3\x31\xc0\xc3\x90"
          b"\x10\x10\x40\x00\x16\x10\x40\x00\x1c\x10\x40\x00")  # the table inside the function
RECORDS = [{"address": 0x402000, "symbol": "_DrawGameMessages", "size": 16},
           {"address": 0x403000, "symbol": "@DrawCoinTotal@4", "size": 16},
           {"address": 0x800000, "symbol": "_g_state", "size": 16}, {"address": None, "symbol": "_x", "size": None}]


@unittest.skipUnless(diffclass.available(), "capstone is not installed")
class FingerprintTests(unittest.TestCase):
    def compare(self, retail, ours):
        result = fingerprint.compare(retail, ours, VA, fingerprint.namer(RECORDS))
        return result["group"], result["distance"], [text for _, text in result["differences"]]

    def test_exact_input_has_distance_zero(self):
        for code in (CALL_A, STORES, FRAME_30, SWITCH):
            with self.subTest(code=code):
                self.assertEqual(self.compare(code, code), ("D", 0, []))

    def test_calls_are_named(self):
        self.assertEqual(self.compare(CALL_A, CALL_B),
                         ("A", 2, ["call retail-only DrawGameMessages", "call ours-only DrawCoinTotal"]))

    def test_tail_jump_is_a_call_and_a_jump_inside_is_not(self):
        features = fingerprint.features(TAIL, VA)
        self.assertEqual(dict(features["calls"]), {0x402000: 1})
        self.assertEqual((features["branches"], features["returns"]), (1, 1))

    def test_branch_and_return_counts(self):
        self.assertEqual(self.compare(BRANCH, XOR)[:2], ("A", 2))
        self.assertEqual(self.compare(BRANCH, XOR)[2][:2], ["conditional branches retail 1 ours 0",
                                                             "returns retail 2 ours 1"])

    def test_indirect_calls_count_by_form(self):
        self.assertEqual(self.compare(INDIRECT_10, INDIRECT_14),
                         ("A", 2, ["call retail-only indirect [reg+0x10]", "call ours-only indirect [reg+0x14]"]))

    def test_field_reads(self):
        group, distance, differences = self.compare(FIELD_TWICE, FIELD_ONCE)
        self.assertEqual((group, distance), ("B", 1))
        self.assertEqual(differences[0], "field +0x58 word read retail 2 ours 1")

    def test_writes_lea_and_globals(self):
        group, distance, differences = self.compare(STORES, LOADS)
        self.assertEqual((group, distance), ("B", 4))
        self.assertEqual(set(differences[:4]), {"lea +0x10 retail 1 ours 0", "field +0x8 dword read retail 0 ours 1",
                                                "field +0x8 dword write retail 1 ours 0",
                                                "global g_state+0x4 dword write retail 0 ours 1"})

    def test_frame_and_saved_registers(self):
        self.assertEqual(self.compare(FRAME_30, FRAME_18),
                         ("C", 3, ["frame retail 0x30 ours 0x18", "saved retail-only esi", "saved ours-only edi"]))
        self.assertEqual(fingerprint.features(FRAME_30, VA)["saved"], ["esi"])  # the second push is an argument

    def test_instruction_mix(self):
        self.assertEqual(self.compare(XOR, MOV), ("C", 0, ["mnemonics retail-only xor; ours-only mov"]))

    def test_order_and_registers_only(self):
        self.assertEqual(self.compare(ORDER_1, ORDER_2), ("D", 0, []))

    def test_jump_table_is_not_decoded(self):
        features = fingerprint.features(SWITCH, VA)
        self.assertEqual((features["branches"], features["returns"], dict(features["calls"])), (1, 3, {}))
        self.assertEqual(self.compare(SWITCH, ORDER_1)[0], "A")

    def test_report_fields_cap_the_hints(self):
        many = b"".join(bytes([0x8b, 0x41, offset]) for offset in range(0, 40, 4)) + b"\xc3"  # mov eax, [ecx+N]
        result = fingerprint.fields(many, XOR, VA)
        self.assertEqual(result["structure"], {"group": "B", "distance": 10})
        self.assertEqual(len(result["hints"]), fingerprint.HINTS)

    def test_names(self):
        name = fingerprint.namer(RECORDS)
        self.assertEqual((name(0x402000), name(0x403000), name(0x80000c), name(0x900000)),
                         ("DrawGameMessages", "DrawCoinTotal", "g_state+0xc", "0x00900000"))

    def test_summary(self):
        rows = [{"target_size": 10, "structure": {"group": "A", "distance": 2}},
                {"target_size": 5, "structure": {"group": "A", "distance": 1}}, {"target_size": 7}]
        self.assertEqual(fingerprint.summary(rows), {"A": [2, 15], "B": [0, 0], "C": [0, 0], "D": [0, 0]})


def row(address, name, status="different", size=100, group="A", distance=1):
    found = {"address": address, "name": name, "status": status, "target_size": size}
    if status == "different":
        found.update({"structure": {"group": group, "distance": distance}, "objdiff_percent": 90.0})
    return found


class OpenFunctionsTests(unittest.TestCase):
    """config/functions-open.csv: one row per differing function, agents' text kept."""

    def test_sync_adds_removes_renames_and_keeps_the_text(self):
        rows = [row("0x00402000", "Later"), row("0x00401000", "Renamed"), row("0x00403000", "Done", "exact")]
        current = fingerprint.parse_open("address,name,tried,lead\n"
                                         "0x00401000,Old,\"a, b; c\",parked: needs the real type\n"
                                         "0x00403000,Done,x,y\n0x00409000,Gone,,\n")
        text = fingerprint.format_open(fingerprint.sync_open(rows, current))
        self.assertEqual(text, "address,name,tried,lead\n"
                               "0x00401000,Renamed,\"a, b; c\",parked: needs the real type\n"
                               "0x00402000,Later,,\n")
        self.assertEqual(fingerprint.format_open(fingerprint.sync_open(rows, fingerprint.parse_open(text))), text)

    def test_errors(self):
        rows = [row("0x1", "A"), row("0x2", "B"), row("0x3", "C", "exact")]
        current = {"0x1": {"address": "0x1", "tried": "x" * 601, "lead": ""},
                   "0x3": {"address": "0x3", "tried": "", "lead": ""}}
        self.assertEqual(fingerprint.open_errors(rows, current),
                         ["0x2: differing function has no row", "0x3: not a differing function",
                          "0x1: tried is 601 characters (at most 600)"])
        current["0x1"]["tried"] = "x" * 600
        current["0x2"] = current.pop("0x3")
        self.assertEqual(fingerprint.open_errors(rows, current), [])

    def test_next_lists_the_largest_open_functions_of_a_group(self):
        rows = [row("0x1", "Small", size=50), row("0x2", "Big", size=500), row("0x3", "Parked", size=900),
                row("0x4", "OtherGroup", size=800, group="B"), row("0x5", "Exact", "exact", size=1000)]
        with tempfile.TemporaryDirectory() as temp:
            report, csv = Path(temp) / "matching.json", Path(temp) / "open.csv"
            report.write_text(json.dumps({"functions": rows}))
            csv.write_text("address,name,tried,lead\n0x1,Small,,\n0x2,Big,moved the store: distance 3,"
                           "try the Android type\n0x3,Parked,,parked: waits for the camera struct\n0x4,OtherGroup,,\n")
            with contextlib.redirect_stdout(io.StringIO()) as out:
                fingerprint.main(["--next", "--group", "A", "--report", str(report), "--open", str(csv)])
            self.assertEqual(out.getvalue(), "0x2 Big size 500 group A distance 1 objdiff 90.00%\n"
                                             "  tried: moved the store: distance 3\n"
                                             "  lead:  try the Android type\n"
                                             "0x1 Small size 50 group A distance 1 objdiff 90.00%\n"
                                             "  tried: -\n  lead:  -\n")
            with contextlib.redirect_stdout(io.StringIO()) as out:
                fingerprint.main(["--next", "--min-size", "100", "-n", "1", "--report", str(report),
                                  "--open", str(csv)])
            self.assertTrue(out.getvalue().startswith("0x4 OtherGroup size 800 group B"))
            self.assertEqual(out.getvalue().count("size"), 1)

    def test_seeded_file_follows_the_report(self):
        root = Path(fingerprint.__file__).resolve().parents[2]
        rows = json.loads((root / "matching.json").read_text())["functions"]
        self.assertEqual(fingerprint.open_errors(rows, fingerprint.read_open()), [])


if __name__ == "__main__":
    unittest.main()
