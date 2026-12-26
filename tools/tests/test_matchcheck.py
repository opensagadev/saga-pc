"""matching.json is checked against hashes of the original's bytes, without the original."""
from pathlib import Path
import struct
import tempfile
import unittest

from tools import matchcheck
from tools.lib import DefinitionIndex
from tools.tests.fixtures import BASE, coff_bytes, object_data
from compare import recorded
from compare.binary import COFF

CODE = b"\xe8\0\0\0\0\xc3"
CALLER, CALLEE, DATA = BASE + 0x1000, BASE + 0x2000, BASE + 0x5000


class MatchCheckTests(unittest.TestCase):
    def load(self, data):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "unit.obj"
            path.write_bytes(data)
            return COFF(path)

    def setUp(self):
        self.function = self.load(coff_bytes(CODE, [(1, "_g", 20)], len(CODE)))
        name = next(s["name"] for s in self.function.defined_symbols() if s["type"] & 0x20)
        callee = next(s["name"] for s in self.function.symbols if s["section"] == 0)
        self.records = [{"symbol": name, "address": CALLER, "size": len(CODE)},
                        {"symbol": callee, "address": CALLEE, "size": 1},
                        {"symbol": "_data", "address": DATA, "size": 4}]
        original = b"\xe8" + struct.pack("<i", CALLEE - (CALLER + 5)) + b"\xc3"
        self.hashes = {(CALLER, len(CODE)): recorded.digest(original), (CALLEE, 1): recorded.digest(b"\xc3"),
                       (DATA, 4): recorded.digest(b"\1\0\0\0")}
        self.name = name

    def statuses(self, data=b"\1\0\0\0"):
        index = DefinitionIndex({"src/a.cpp": self.function, "src/b.cpp": self.load(object_data(data))})
        return matchcheck.statuses(self.records, index, self.hashes)

    def test_relocated_functions_and_data_are_exact(self):
        self.assertEqual(self.statuses(), {(CALLER, self.name): "exact", (DATA, "_data"): "exact"})

    def test_other_bytes_and_other_callees_differ(self):
        self.assertEqual(self.statuses(data=b"\2\0\0\0")[DATA, "_data"], "different")
        self.records[1]["address"] += 16
        self.assertEqual(self.statuses()[CALLER, self.name], "different")

    def test_a_symbol_without_a_recorded_hash_is_reported(self):
        del self.hashes[DATA, 4]
        self.assertEqual(self.statuses()[DATA, "_data"], "no hash")

    def test_disagreements_name_false_matches_unreported_matches_and_missing_rows(self):
        def row(address, status):
            return {"address": f"0x{address:08x}", "symbol": "_x", "status": status}
        report = {"functions": [row(1, "exact"), row(2, "different"), row(3, "exact"), row(4, "unknown size")],
                  "data": [row(5, "exact"), row(6, "not implemented")]}
        found = {(1, "_x"): "exact", (2, "_x"): "exact", (3, "_x"): "different", (7, "_x"): "exact"}
        self.assertEqual(matchcheck.disagreements(report, found), [
            (2, "_x", "different", "exact"), (3, "_x", "exact", "different"),
            (5, "_x", "exact", "not implemented"), (7, "_x", "missing", "exact")])


if __name__ == "__main__":
    unittest.main()
