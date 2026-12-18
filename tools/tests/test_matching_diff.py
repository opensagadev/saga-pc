"""Pull request matching report (tools/matching_diff.py) from small matching.json fixtures."""
import json
from pathlib import Path
import tempfile
import unittest

from tools import matching_diff


def function(name, address, exact=False, score=None, status=None, unit="src/a.cpp"):
    record = {"name": name, "symbol": "_" + name, "address": f"0x{address:08x}", "units": [unit] if unit else [],
              "target_size": 16, "exact_match": exact, "objects": [],
              "status": status or ("exact" if exact else "different" if score is not None else "not implemented")}
    if score is not None or exact:
        record["objdiff_percent"] = 100.0 if exact else score
    return record


def report(functions, exact_functions, exact=60.0, fuzzy=90.0):
    return {"format_version": 2, "functions": functions,
            "progress": {"matching_with_padding_percent": exact, "fuzzy_coverage_percent": fuzzy,
                         "matched_functions": exact_functions, "mapped_functions": len(functions)}}


class MatchingDiffTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)

    def load(self, name, data):
        path = Path(self.tmp.name) / name
        path.write_text(json.dumps(data))
        return matching_diff.load_report(path)

    def test_changes_are_ordered_and_counted(self):
        old = self.load("old.json", report([
            function("Kept", 0x401000, exact=True), function("Lost", 0x401010, exact=True),
            function("Gained", 0x401020, score=80.0), function("Better", 0x401030, score=50.0),
            function("Worse", 0x401040, score=70.0), function("New", 0x401050)], 2))
        new = self.load("new.json", report([
            function("Kept", 0x401000, exact=True), function("Lost", 0x401010, score=99.0),
            function("Gained", 0x401020, exact=True), function("Better", 0x401030, score=60.0),
            function("Worse", 0x401040, score=65.0), function("New", 0x401050, score=40.0, unit="src/b.cpp")],
            2, exact=61.5, fuzzy=90.0))
        changes = matching_diff.compare(old.functions, new.functions)
        self.assertEqual([c.current.label for c in changes], ["Lost", "Worse", "Gained", "New", "Better"])
        text = matching_diff.render(old, new, changes, "base", "head")
        self.assertTrue(text.startswith(matching_diff.REPORT_MARKER))
        self.assertIn("**+1 exact** · **−1 exact lost** · **3 improved** · **2 regressed** · 5 changed", text)
        self.assertIn("60.000% → **61.500%** (▲ +1.500 pp)", text)
        self.assertIn("90.000% → **90.000%** (— no change)", text)
        self.assertIn("2 → **2** (— no change)", text)
        self.assertIn("exact → 99.00%", text)
        self.assertIn("not implemented → 40.00%", text)
        self.assertNotIn("Kept", text)
        grouped = matching_diff.render(old, new, changes, "base", "head", detail_limit=2)
        self.assertIn("### Changes by unit", grouped)
        self.assertIn("(2 of 5)", grouped)

    def test_old_format_base_compares_with_committed_head(self):
        from tools import match
        base = report([function("Kept", 0x401000, exact=True), function("Gained", 0x401010, score=80.0)], 1)
        base["inputs"], base["objects"] = {"Makefile": "0" * 64}, {"build/a.obj": "1" * 64}
        head = report([function("Kept", 0x401000, exact=True), function("Gained", 0x401010, exact=True)], 2)
        head.update(format_version=3, data=[], inputs={}, objects={})
        old = self.load("old.json", base)
        path = Path(self.tmp.name) / "new.json"
        match.write_committed(path, head)
        self.assertNotIn('"objects"', path.read_text())
        new = matching_diff.load_report(path)
        changes = matching_diff.compare(old.functions, new.functions)
        self.assertEqual([c.current.label for c in changes], ["Gained"])
        self.assertEqual(new.exact_functions, 2)

    def test_aliases_count_once_with_the_best_entry(self):
        rows = [function("??_EThing@@UAEPAXI@Z", 0x402000, status="unknown size", unit=None),
                function("??_GThing@@UAEPAXI@Z", 0x402000, exact=True)]
        loaded = self.load("aliases.json", report(rows, 1))
        self.assertEqual(len(loaded.functions), 1)
        only = loaded.functions[0x402000]
        self.assertTrue(only.exact)
        self.assertEqual(only.label, "??_GThing@@UAEPAXI@Z / ??_EThing@@UAEPAXI@Z")
        self.assertEqual(matching_diff.compare(loaded.functions, loaded.functions), [])

    def test_no_changes_and_bad_reports(self):
        same = self.load("same.json", report([function("A", 0x401000, exact=True)], 1))
        self.assertIn("No function changed", matching_diff.render(same, same, [], "a", "b"))
        with self.assertRaises(ValueError):
            self.load("bad.json", {"functions": []})

    def test_structure_distance_changes(self):
        def scored(name, address, distance=None):
            row = function(name, address, score=50.0)
            if distance is not None:
                row["structure"] = {"group": "A", "distance": distance}
            return row
        old = self.load("old.json", report([scored("Fell", 0x401000, 5), scored("Rose", 0x401010, 1),
                                            scored("Same", 0x401020, 2), scored("Unrecorded", 0x401030)], 0))
        new = self.load("new.json", report([scored("Fell", 0x401000, 2), scored("Rose", 0x401010, 3),
                                            scored("Same", 0x401020, 2), scored("Unrecorded", 0x401030, 4)], 0))
        text = matching_diff.render(old, new, matching_diff.compare(old.functions, new.functions), "a", "b")
        self.assertIn("### Structure", text)
        self.assertIn("Fell (1):", text)
        self.assertIn("<code>Fell</code><br><sub>0x00401000</sub> | <code>src/a.cpp</code> | 5 → 2 |", text)
        self.assertIn("| 1 → 3 |", text)
        self.assertNotIn("Same", text)
        self.assertNotIn("Unrecorded", text)
        plain = self.load("plain.json", report([scored("Fell", 0x401000)], 0))
        self.assertNotIn("### Structure", matching_diff.render(plain, new, [], "a", "b"))


if __name__ == "__main__":
    unittest.main()
