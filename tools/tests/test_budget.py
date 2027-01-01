"""The limits in config/*-budget.json; no build or originals needed."""
import unittest

import tools.lib  # noqa: F401 (finds the shared tools)
import decomp  # noqa: F401 (tells the shared tools about this game)
from source import budget
from tools.lib import ROOT


class BudgetFileTests(unittest.TestCase):
    def test_files_name_each_counter_once(self):
        for path, _ in set(budget.TOOLS.values()):
            whole = budget.load(ROOT / path)
            self.assertEqual(set(whole), {"ceilings", "report"}, path)
            ceilings = whole["ceilings"]
            for value in ceilings.values():
                keys = set(value) if isinstance(value, dict) else set(ceilings)
                self.assertFalse(keys & set(whole["report"]), path)


if __name__ == "__main__":
    unittest.main()
