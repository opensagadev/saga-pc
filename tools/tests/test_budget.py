"""Ceilings and report counters (tools/scan/budget.py); no build or originals needed."""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest

from tools.scan import budget

BUDGET = {"ceilings": {"goto": 2, "noinline": 4}, "report": ["address-name"]}


class BudgetTests(unittest.TestCase):
    def test_ceiling_exceeded_fails(self):
        with tempfile.TemporaryDirectory() as temp, contextlib.redirect_stderr(io.StringIO()) as err:
            status, over = budget.check("oddscan", {"goto": 3, "noinline": 4}, BUDGET, "lower", directory=temp)
        self.assertEqual(status, 1)
        self.assertEqual(over, [("goto", 3, 2)])
        self.assertIn("goto has 3, ceiling 2", err.getvalue())

    def test_report_counter_rising_passes(self):
        with tempfile.TemporaryDirectory() as temp, contextlib.redirect_stdout(io.StringIO()):
            status, over = budget.check("oddscan", {"goto": 2, "address-name": 9999}, BUDGET, "lower", directory=temp)
            self.assertEqual(json.loads((Path(temp) / "oddscan.json").read_text())["address-name"], 9999)
        self.assertEqual((status, over), (0, []))

    def test_counter_in_neither_section_is_a_ceiling_of_zero(self):
        over, under = budget.compare({"goto": 1, "new": 2, "zero": 0}, BUDGET)
        self.assertEqual(over, [("new", 2, None)])
        self.assertEqual(under, [("goto", 1, 2), ("noinline", 0, 4)])

    def test_lowered_never_raises_or_adds(self):
        new = budget.lowered(BUDGET, {"goto": 1, "noinline": 7, "c": 9, "address-name": 5})
        self.assertEqual(new, {"ceilings": {"goto": 1, "noinline": 4}, "report": ["address-name"]})
        self.assertEqual(budget.lowered({}, {"a": 1}), {"ceilings": {"a": 1}, "report": []})

    def test_warning_section(self):
        whole = {"ceilings": {"Matching": {"C4133": 1}, "Debug": {"C4133": 2}}, "report": []}
        self.assertEqual(budget.compare({"C4133": 2}, budget.section(whole, "Matching"))[0], [("C4133", 2, 1)])
        self.assertEqual(budget.compare({"C4133": 2}, budget.section(whole, "Debug")), ([], []))

    def test_stats_prints_every_counter(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "config").mkdir()
            budget.write(root / "config/oddscan-budget.json", BUDGET)
            budget.record("oddscan", {"goto": 3, "noinline": 1, "address-name": 50}, root / "build/stats")
            with contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(budget.stats(root), 0)
        lines = out.getvalue().splitlines()
        self.assertTrue(any(line.split()[:4] == ["oddscan", "goto", "ceiling", "3"] and "OVER" in line
                            for line in lines))
        self.assertTrue(any(line.split() == ["oddscan", "address-name", "report", "50"] for line in lines))
        self.assertIn("not run yet: declscan", lines[-1])

    def test_config_files_name_each_counter_once(self):
        for path, _ in set(budget.TOOLS.values()):
            whole = budget.load(budget.ROOT / path)
            self.assertEqual(set(whole), {"ceilings", "report"}, path)
            ceilings = whole["ceilings"]
            for value in ceilings.values():
                keys = set(value) if isinstance(value, dict) else set(ceilings)
                self.assertFalse(keys & set(whole["report"]), path)


if __name__ == "__main__":
    unittest.main()
