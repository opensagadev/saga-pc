import contextlib
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest import mock

from tools import proof


def report(functions, data=()):
    return {"functions": [{"address": a, "name": n, "status": "exact"} for a, n in functions],
            "data": [{"address": a, "name": n, "status": "exact"} for a, n in data], "progress": {}}


class VerdictTests(unittest.TestCase):
    def verdict(self, fragile, before, after):
        with mock.patch.object(proof, "fragile_names", return_value=fragile), \
                contextlib.redirect_stdout(io.StringIO()) as out:
            return proof.verdict(before, after), out.getvalue()

    def test_fragile_losses_are_counted_apart(self):
        before = report([("0x1", "Fragile"), ("0x2", "Solid")])
        (lost, fragile, text), out = self.verdict({"Fragile"}, before, report([("0x2", "Solid"), ("0x3", "New")]))
        self.assertEqual((lost, fragile), (0, 1))
        self.assertIn("functions 2->2 (+1 -0, 1 fragile lost)", text)
        self.assertIn("fragile lost: Fragile 0x1", out)
        (lost, fragile, _), _ = self.verdict(set(), before, report([("0x1", "Fragile")]))
        self.assertEqual((lost, fragile), (1, 0))

    def test_fragile_entries_match_symbol_or_name(self):
        before = {"functions": [{"address": "0x1", "name": "?F@@YAXH@Z", "symbol": "?F@@YAXH@Z", "status": "exact"},
                                {"address": "0x2", "name": "Gizmo::Draw", "symbol": "?Draw@Gizmo@@QAEXXZ",
                                 "status": "exact"}], "data": [], "progress": {}}
        (lost, fragile, _), _ = self.verdict({"?F@@YAXH@Z", "Gizmo::Draw"}, before, report([]))
        self.assertEqual((lost, fragile), (0, 2))
        # A plain name no longer covers a mangled symbol.
        (lost, fragile, _), _ = self.verdict({"F"}, before, report([]))
        self.assertEqual((lost, fragile), (2, 0))

    def test_filler_that_an_exact_array_took_in_is_not_lost(self):
        def data(*rows):
            return {"functions": [], "progress": {}, "data": [dict(address=a, name=n, target_size=size, status="exact")
                                              for a, n, size in rows]}
        before = data(("0x10", "array", 16), ("0x20", "filler", 16))
        (lost, _, _), out = self.verdict(set(), before, data(("0x10", "array", 32)))
        self.assertEqual(lost, 0)
        self.assertIn("merged data 0x20 filler", out)
        (lost, _, _), _ = self.verdict(set(), before, data(("0x10", "array", 24)))
        self.assertEqual(lost, 1)

    def test_list_file_with_comments(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "fragile.txt"
            path.write_text("# header\n?F@@YAXH@Z  # reason\n\nGizmo::Draw # in a class\n")
            self.assertEqual(proof.fragile_names(path), {"?F@@YAXH@Z", "Gizmo::Draw"})

    def test_config_list_names_exact_functions(self):
        names = proof.fragile_names()
        rows = json.loads((proof.ROOT / "matching.json").read_text())["functions"]
        known = {r["symbol"] for r in rows if r.get("status") == "exact"} | {r["name"] for r in rows if r.get("status") == "exact"}
        self.assertTrue(names)
        self.assertLessEqual(names, known)


def differing(address, name, distance, percent, hints=()):
    return {"address": address, "name": name, "status": "different", "objdiff_percent": percent,
            "structure": {"group": "A", "distance": distance}, "hints": list(hints)}


class StructureVerdictTests(unittest.TestCase):
    def verdict(self, before, after):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            return proof.structure_verdict(before, after), out.getvalue()

    def test_closer_and_worse_over_functions_that_differ_before_and_after(self):
        before = {"functions": [differing("0x1", "Closer", 5, 90.0), differing("0x2", "Worse", 2, 95.0),
                                differing("0x3", "Same", 1, 80.0), differing("0x4", "Exact", 3, 70.0)]}
        after = {"functions": [differing("0x1", "Closer", 3, 85.0), differing("0x2", "Worse", 4, 97.5),
                               differing("0x3", "Same", 1, 81.0), {"address": "0x4", "name": "Exact",
                                                                   "status": "exact"}]}
        (worse, text), out = self.verdict(before, after)
        self.assertEqual(worse, 1)
        self.assertEqual(text, "structure 1 closer, 1 worse; objdiff percent 2 up, 1 down")
        self.assertIn("structure worse: Worse 0x2 distance 2->4, objdiff 95.00->97.50%", out)
        self.assertNotIn("Closer", out)

    def test_a_falling_percent_alone_is_not_worse(self):
        (worse, _), out = self.verdict({"functions": [differing("0x1", "F", 2, 99.0)]},
                                       {"functions": [differing("0x1", "F", 2, 60.0)]})
        self.assertEqual(worse, 0)
        self.assertEqual(out, "")

    def test_a_base_row_without_structure_is_skipped(self):
        old = differing("0x1", "F", 0, 90.0)
        del old["structure"]
        (worse, text), _ = self.verdict({"functions": [old]}, {"functions": [differing("0x1", "F", 9, 90.0)]})
        self.assertEqual(worse, 0)
        self.assertIn("structure 0 closer, 0 worse", text)


class ProofVerdictTests(unittest.TestCase):
    """main() with the build and the checks stubbed: the verdict decides the exit code."""

    def run_main(self, *flags, before=None, after=None):
        before = before or report([("0x1", "Fragile"), ("0x2", "Solid")])
        after = after or report([("0x2", "Solid")])

        def git(command, **kwargs):
            return mock.Mock(stdout=json.dumps(before), returncode=0)
        with tempfile.TemporaryDirectory() as temp:
            matching = Path(temp) / "matching.json"
            matching.write_text(json.dumps(after))
            with mock.patch.object(proof, "ROOT", Path(temp)), \
                    mock.patch.object(proof, "fragile_names", return_value={"Fragile"}), \
                    mock.patch.object(proof, "run", return_value=0), \
                    mock.patch.object(proof, "wait_for_memory"), \
                    mock.patch.object(proof, "open", mock.mock_open(), create=True), \
                    mock.patch.object(proof, "object_digests", return_value={}), \
                    mock.patch.object(proof, "proven_state", return_value={}), \
                    mock.patch.object(proof, "record_state") as record, \
                    mock.patch("tools.match.refresh"), \
                    mock.patch.object(proof.subprocess, "run", side_effect=git), \
                    contextlib.redirect_stdout(io.StringIO()) as out:
                code = proof.main(["--no-checks", *flags])
        return code, out.getvalue(), record.called

    def test_fragile_loss_fails_without_the_flag(self):
        code, out, recorded = self.run_main()
        self.assertEqual(code, 1)
        self.assertFalse(recorded)
        self.assertIn("fragile lost: Fragile", out)
        self.assertIn("proof: FAIL", out)

    def test_fragile_loss_passes_with_the_flag(self):
        code, out, recorded = self.run_main("--allow-fragile")
        self.assertEqual(code, 0)
        self.assertTrue(recorded)
        self.assertIn("proof: PASS", out)
        self.assertIn("1 fragile lost, allowed", out)

    def structure(self, *flags):
        """F's distance rose from 2 to 4."""
        return self.run_main(*flags, before={"functions": [differing("0x1", "F", 2, 95.0)], "data": []},
                             after={"functions": [differing("0x1", "F", 4, 97.0)], "data": []})

    def test_rising_distance_fails_without_the_flag(self):
        code, out, recorded = self.structure()
        self.assertEqual(code, 1)
        self.assertFalse(recorded)
        self.assertIn("structure worse: F 0x1 distance 2->4, objdiff 95.00->97.00%", out)
        self.assertIn("structure 0 closer, 1 worse", out)
        self.assertIn("proof: FAIL", out)

    def test_rising_distance_passes_with_the_flag(self):
        code, out, recorded = self.structure("--allow-structure")
        self.assertEqual(code, 0)
        self.assertTrue(recorded)
        self.assertIn("1 worse; objdiff percent 1 up, 0 down, allowed", out)
        self.assertIn("proof: PASS", out)


class ProvenStateTests(unittest.TestCase):
    def test_a_report_proven_in_another_worktree_supplies_its_objects(self):
        with tempfile.TemporaryDirectory() as temp:
            temp = Path(temp)
            states = [temp / "a/state.json", temp / "b/state.json"]
            with mock.patch.dict(os.environ, {"SAGA_CACHE_DIR": str(temp / "cache")}), \
                    mock.patch.object(proof, "matching_digest", return_value="m1"):
                with mock.patch.object(proof, "STATE", states[0]):
                    proof.record_state({"build/obj/a.obj": "1"})
                with mock.patch.object(proof, "STATE", states[1]):
                    self.assertEqual(proof.proven_state(), {"objects": {"build/obj/a.obj": "1"}, "matching": "m1"})
                    with mock.patch.object(proof, "matching_digest", return_value="m2"):
                        self.assertEqual(proof.proven_state(), {})
            with mock.patch.dict(os.environ, {}, clear=True), mock.patch.object(proof, "STATE", states[1]), \
                    mock.patch.object(proof, "matching_digest", return_value="m1"):
                self.assertEqual(proof.proven_state(), {})
            self.assertEqual(json.loads(states[0].read_text())["matching"], "m1")


if __name__ == "__main__":
    unittest.main()
