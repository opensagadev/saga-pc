"""How the shared tools see this repository (tools/decomp.py)."""
import unittest
from unittest.mock import patch

from tools.decomp import SagaPc, project
from tools.lib import ROOT


class FunctionTests(unittest.TestCase):
    def setUp(self):
        records = [{"symbol": symbol, "address": address, "size": 16} for symbol, address in
                   (("_Exact", 0x401000), ("?Draw@Menu@@QAEXH@Z", 0x402000), ("_Unwritten", 0x403000), ("_Mapped", None))]
        rows = [{"symbol": "_Exact", "units": ["src/a.c"], "status": "exact"},
                {"symbol": "?Draw@Menu@@QAEXH@Z", "units": ["src/b.cpp"], "status": "different"},
                {"symbol": "_Unwritten", "units": [], "status": "missing"}]
        self.game = SagaPc()
        self.game.report = {row["symbol"]: row for row in rows}
        with patch("tools.decomp.lib.load_symbols", return_value=records):
            self.assertEqual(len(self.game.records), 3)

    def test_a_function_is_found_by_source_name_linker_name_or_address(self):
        draw = project.Function(ROOT / "src/b.cpp", 0x402000, "?Draw@Menu@@QAEXH@Z", "Draw")
        for selector in ("Draw", "?Draw@Menu@@QAEXH@Z", "0x00402000"):
            self.assertEqual(self.game.functions([selector]), [draw])
        self.assertEqual(self.game.functions(["Unwritten"]), [])

    def test_without_a_name_only_functions_that_differ(self):
        self.assertEqual([f.name for f in self.game.functions([])], ["Draw"])


if __name__ == "__main__":
    unittest.main()
