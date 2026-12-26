"""Keep native objdiff similarity separate from exact original code coverage."""
from pathlib import Path
from contextlib import ExitStack, redirect_stdout
import io
import json
import os
import shutil
import struct
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from tools import linkorder, match
from tools.tests.fixtures import write_toolchain
from compare.binary import write_function
from compare.coverage import progress
from tools.decomp import badges


class ProgressTests(unittest.TestCase):
    target = {"text_va": "0x401000", "text_size": "0x1000"}

    def row(self, address=0x401000, size=16, exact=True):
        return {"name": "f", "address": hex(address), "target_size": size,
                "exact_match": exact, "objdiff_percent": 100.0}

    def test_badge_section_counts_the_game_functions(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(match, "ROOT", Path(temp)):
            path = Path(temp) / "README.md"
            path.write_text("<!-- matching-badge -->\nold<!-- /matching-badge -->\n\n"
                            "<!-- mapping-badge -->\nold<!-- /mapping-badge -->\n")
            match.update_badge({**progress([], self.target), "mapping_code_percent": 90, "mapping_file_backed_data_percent": 40,
                                "mapping_zero_fill_data_percent": 5, "game_functions": 14214,
                                "exact_game_functions": 13976, "differing_game_functions": 180,
                                "unwritten_game_functions": 58, "library_functions": 1588})
            text = path.read_text()
            self.assertIn("byte-identical functions (linked libraries included). One differing", text)
            self.assertIn("**Functions**\n\n- **13,976 of 14,214** game functions are byte-identical (98.32%)\n"
                          "- 180 still differ\n- 58 are not written yet\n- 1,588 library functions are not "
                          "counted\n\n**Identified in the executable**\n\n", text)
            self.assertNotIn("functions-exact", text)

    def test_layout_match_counts_functions_followed_as_in_the_original(self):
        rows = [{**self.row(address, 16), "symbol": symbol, "units": [unit]} for address, symbol, unit in (
            (0x401000, "_a", "src/x/one.cpp"), (0x401010, "one.cpp:_s", "src/x/one.cpp"),
            (0x401020, "_b", "src/x/two.cpp"), (0x401030, "lib#1:_s", "lib/lib.lib/00001:three.obj"))]
        line = " 0001:{:08x}       {}                 {:08x} f   {}\n".format

        def kept(*placed):
            return linkorder.layout_match(rows, "".join(line(0, name, address, owner) for name, address, owner in placed))
        ours = [("_a", 0x501000, "one.obj"), ("_s", 0x501010, "one.obj"), ("_b", 0x501020, "two.obj"),
                ("_s", 0x501030, "LIB:three.obj")]
        self.assertEqual(kept(*ours), (3, 3))
        # An extra function between two moves the second away; so does another order, and a missing one.
        self.assertEqual(kept(*ours[:2], ("_b", 0x501030, "two.obj"), ("_s", 0x501040, "LIB:three.obj")), (2, 3))
        self.assertEqual(kept(ours[0], ("_b", 0x501010, "two.obj"), ("_s", 0x501020, "one.obj"), ours[3]), (0, 3))
        self.assertEqual(kept(ours[0], *ours[2:]), (1, 3))

    def test_executable_match_counts_bytes_at_the_same_place(self):
        def image(stamp, body):
            header = bytearray(0x100)
            struct.pack_into("<I", header, 0x3c, 0x80)
            struct.pack_into("<I", header, 0x88, stamp)
            struct.pack_into("<I", header, 0xd8, stamp + 1)  # The checksum depends on the time of the build.
            return bytes(header) + body
        original = image(0x11111111, b"abcdefgh")
        # The build time and the checksum do not count, also not a second copy of the time.
        self.assertEqual(linkorder.executable_match(original, image(0x22222222, b"abcdefgh")), (0x100, 0x100))
        self.assertEqual(linkorder.executable_match(image(0x11111111, b"abcd" + b"\x11" * 4),
                                                    image(0x22222222, b"abcd" + b"\x22" * 4)), (0xfc, 0xfc))
        self.assertEqual(linkorder.executable_match(original, image(0x22222222, b"abXdefg")), (0xfe, 0x100))

    def test_vendored_objects_link_where_the_report_places_them(self):
        with tempfile.TemporaryDirectory() as temp:
            units, report = Path(temp) / "units.csv", Path(temp) / "matching.json"
            units.write_text("start,our_files\n0x401000,x/one.cpp:16\n0x403000,x/two.cpp:16\n")
            report.write_text(json.dumps({"functions": [
                {"address": "0x00402010", "units": ["lib/ogg-vorbis/vorbis/info.c"]},
                {"address": "0x00402000", "units": ["lib/ogg-vorbis/vorbis/info.c"]}], "data": []}))
            keys = linkorder.source_keys(units, report)
        objects = [f"build/obj/{name}.obj" for name in ("x/two", "vendored/vorbis/info", "none", "x/one")]
        self.assertEqual(linkorder.ordered(objects, keys), [objects[3], objects[1], objects[0], objects[2]])

    def test_a_unit_with_only_data_links_behind_the_owner_of_the_data_in_front(self):
        def row(address, unit):
            return {"address": hex(address), "units": [unit]}
        data = [row(0x500000, "src/x/one.cpp"), row(0x500010, "src/x/table.c"), row(0x500020, "src/x/table.c"),
                row(0x500030, "lib/libcmt.lib/00001:a.obj"), row(0x500040, "src/x/two.cpp"),
                row(0x500050, "src/x/table.c"), row(0x500060, "src/x/spread.c"), row(0x500070, "src/x/one.cpp"),
                row(0x500080, "src/x/spread.c")]
        self.assertEqual(linkorder.data_neighbours(data, {"x/one": 0x401000, "x/two": 0x402000}), {"x/table": "x/one"})

    def test_the_units_go_into_the_library_that_covers_their_address(self):
        libraries = {"engine": 0x405000, "shader": 0x409000}
        keys = {"x/game": 0x401000, "x/shader": 0x409010, "x/engine": 0x405000}
        objects = [f"build/obj/{name}.obj" for name in ("x/shader", "x/other", "x/engine", "x/game")]
        with patch.object(linkorder, "source_keys", return_value=keys), \
                patch.object(linkorder, "LIBRARIES", libraries):
            for part, expected in ((["--program"], [objects[3], objects[1]]), (["--library", "engine"], [objects[2]]),
                                   (["--library", "shader"], [objects[0]]), (["--libraries"], ["engine", "shader"])):
                with self.subTest(part=part), redirect_stdout(io.StringIO()) as output:
                    linkorder.main([*part, *objects])
                    self.assertEqual(output.getvalue().split(), expected)

    def test_badge_line_and_summary_sentences(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(match, "ROOT", Path(temp)):
            path = Path(temp) / "README.md"
            marker = "<!-- matching-badge -->\nold<!-- /matching-badge -->"
            mapping_marker = "<!-- mapping-badge -->\nold<!-- /mapping-badge -->"
            build_badge = "[![build](https://example.com/build.svg)](https://example.com/build)"
            path.write_text("before\n" + marker + " " + build_badge + "\n\n" + mapping_marker + "\nafter\n")
            stats = {"fuzzy_coverage_percent": 1.29352, "matching_percent": 0.012733,
                     "mapping_code_percent": 24.9999, "mapping_file_backed_data_percent": 25,
                     "mapping_zero_fill_data_percent": 75, "executable_match_percent": 91.9399}
            match.update_badge(stats)
            updated = path.read_text()
            self.assertTrue(updated.startswith("before\n"))
            self.assertTrue(updated.endswith("\nafter\n"))
            self.assertIn("<!-- matching-badge -->\n" + badge_img("fuzzy-code-match", "1.294%", "fuzzy match") + " "
                          + badge_img("exact", "0.013%", "exact match") + " "
                          + badge_img("executable", "91.940%", "whole exe match")
                          + "<!-- /matching-badge --> " + build_badge, updated)
            self.assertNotIn("img.shields.io/badge/", updated)
            names = sorted(path.name for path in (Path(temp) / "docs/badges").iterdir())
            self.assertEqual(names, ["exact.svg", "executable.svg", "fuzzy-code-match.svg"])
            # The details are folded; their numbers are cut off after two decimals, never rounded up.
            self.assertIn("<!-- mapping-badge -->\n<details>\n<summary>What the numbers mean, and more detail"
                          "</summary>\n\n**The badges**\n\n- *Fuzzy match*: ", updated)
            self.assertIn("\n- *Exact match*: the share of all code, by size, in byte-identical functions. One "
                          "differing instruction makes a whole function not exact.\n"
                          "- *Whole exe match*: the share of the whole executable file that is the same as the original, "
                          "byte for byte at the same place. An address inside the code counts as different until the code "
                          "or data it points to stands where the original has it. Only the time of the build is left "
                          "out.\n\n"
                          "**Identified in the executable**\n\n- Code: **24.99%**\n"
                          "- Data in the file: **25.00%**\n- Zero-filled storage: **75.00%**\n\n"
                          "How each number is counted, and every byte not yet covered: "
                          "[docs/mapping/status.md](docs/mapping/status.md).\n\n</details>\n"
                          "<!-- /mapping-badge -->", updated)
            match.update_badge(stats)
            self.assertEqual(path.read_text(), updated)
            for content in ("missing", marker + marker):
                path.write_text(content)
                with self.assertRaisesRegex(ValueError, "one matching-badge"):
                    match.update_badge(stats)
                self.assertEqual(path.read_text(), content)

    def test_badge_colors_follow_the_displayed_value(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(match, "ROOT", Path(temp)):
            path = Path(temp) / "README.md"
            path.write_text("<!-- matching-badge -->\nold<!-- /matching-badge -->\n\n"
                            "<!-- mapping-badge -->\nold<!-- /mapping-badge -->\n")
            for value in (0, 60.5, 99.9996, 100):
                with self.subTest(value=value):
                    match.update_badge({"fuzzy_coverage_percent": value, "matching_percent": value,
                                        "mapping_code_percent": value, "mapping_file_backed_data_percent": value,
                                        "mapping_zero_fill_data_percent": value, "executable_match_percent": value})
                    color = badges.color(value)
                    for svg in (Path(temp) / "docs/badges").glob("*.svg"):
                        self.assertIn(f'fill="#{color}"', svg.read_text())
                        # 100.000 is shown only when nothing is missing.
                        shown = "99.999" if value == 99.9996 else f"{value:.3f}"
                        self.assertIn(f">{shown}%</text>", svg.read_text())


def badge_img(name, message, label):
    return badges.image(badges.Badge(name, label, message, 0))


class LinkedCopyTests(unittest.TestCase):
    keys = {"editor/late": 0x6b0000, "net/early": 0x610000}

    def order(self, *units):
        return [unit for unit, _ in match.linked_first([(unit, None) for unit in units], self.keys)]

    def test_first_copy_in_link_order_is_kept(self):
        self.assertEqual(self.order("src/editor/late.cpp", "src/net/early.cpp"),
                         ["src/net/early.cpp", "src/editor/late.cpp"])

    def test_units_without_an_address_follow_the_others(self):
        self.assertEqual(self.order("lib/zlib/a.c", "src/new.cpp", "src/editor/late.cpp"),
                         ["src/editor/late.cpp", "lib/zlib/a.c", "src/new.cpp"])


class TextCoverageReportTests(unittest.TestCase):
    def test_report_emits_additive_categories_without_changing_legacy_progress(self):
        result, _ = InlinedInventoryTests().run_match([])
        stats = result["text_coverage"]
        self.assertEqual(stats["original_text_bytes"], 4096)
        self.assertEqual(stats["unclassified_text_bytes"], 4096)
        self.assertEqual(stats["strict_original_text_exact_percent"],
                         result["progress"]["matching_percent"])


class PaddingReportTests(unittest.TestCase):
    def test_badge_uses_the_readme_exact_measure_when_reported(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(match, "ROOT", Path(temp)):
            path = Path(temp) / "README.md"
            path.write_text("<!-- matching-badge -->\nold<!-- /matching-badge -->\n\n"
                            "<!-- mapping-badge -->\nold<!-- /mapping-badge -->\n")
            stats = {"fuzzy_coverage_percent": 80, "matching_percent": 30, "matching_with_padding_percent": 31.5,
                     "mapping_code_percent": 90, "mapping_file_backed_data_percent": 40,
                     "mapping_zero_fill_data_percent": 5}
            match.update_badge(stats)
            self.assertIn(badge_img("exact", "31.500%", "exact match"), path.read_text())
            match.update_badge({**stats, "exact_match_percent": 32.25})
            text = path.read_text()
            self.assertIn(badge_img("exact", "32.250%", "exact match"), text)
            self.assertNotIn("30.0", text)
            self.assertNotIn("31.5", text)


class DataPaddingReportTests(unittest.TestCase):
    def test_identified_sentence_counts_padding_and_names_the_shares(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(match, "ROOT", Path(temp)):
            path = Path(temp) / "README.md"
            path.write_text("<!-- matching-badge -->\nold<!-- /matching-badge -->\n\n"
                            "<!-- mapping-badge -->\nold<!-- /mapping-badge -->\n")
            stats = {"fuzzy_coverage_percent": 80, "matching_percent": 30,
                     "mapping_code_percent": 90, "mapping_code_with_padding_percent": 92.5,
                     "mapping_file_backed_data_percent": 40, "mapping_file_backed_data_with_padding_percent": 41,
                     "mapping_zero_fill_data_percent": 5, "mapping_zero_fill_data_with_padding_percent": 5}
            match.update_badge(stats)
            self.assertIn("- Code: **92.50%**\n- Data in the file: **41.00%**\n- Zero-filled storage: **5.00%**\n",
                          path.read_text())
            # Named is a share of the mapped function bytes: 85.5 / (85.5 + 4.5), padding left out.
            match.update_badge({**stats, "mapping_code_named_percent": 85.5,
                                "mapping_code_address_named_percent": 4.5,
                                "mapping_code_address_named_functions": 7,
                                "reproduced_file_backed_data_percent": 20})
            text = path.read_text()
            self.assertIn("- Code: **92.50%** (95.00% by size under real names, 7 small functions still "
                          "`fun_XXXXXXXX`)\n- Data in the file: **41.00%** (20.00% byte for byte)\n", text)
            self.assertNotIn("85.5", text)


class ComparisonCacheTests(unittest.TestCase):
    def test_full_run_stores_only_its_own_entries(self):
        cache = {"a|t|old": {"stem": "a"}, "b|t|x": {"stem": "b"}}
        fresh = {"a|t|new": {"stem": "a"}}
        self.assertEqual(match.stored_comparisons(cache, fresh, partial=False), fresh)

    def test_partial_run_retires_the_entries_of_the_objects_it_rewrote(self):
        # A --function run rewrote stem a's objects with new base bytes: the entry for the old bytes must
        # not survive, or a later run back on the old bytes would score the new objects.
        cache = {"a|t|old": {"stem": "a"}, "b|t|x": {"stem": "b"}}
        fresh = {"a|t|new": {"stem": "a"}}
        self.assertEqual(match.stored_comparisons(cache, fresh, partial=True),
                         {"b|t|x": {"stem": "b"}, "a|t|new": {"stem": "a"}})


class ObjdiffIntegrationTests(unittest.TestCase):
    def test_instruction_gaps_render_on_either_side_without_game_files(self):
        if not (match.ROOT / "build/tools/bin/objdiff-cli").is_file():
            self.skipTest("Run make setup to include the objdiff integration check (required in CI)")
        cli, _ = match.objdiff()
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            short, longer = root / "short.obj", root / "longer.obj"
            write_function(short, "_synthetic", 0x401000, b"\xc3")
            write_function(longer, "_synthetic", 0x401000, b"\x90\xc3")
            for left, right, gap_side in ((short, longer, "left"), (longer, short, "right")):
                with self.subTest(gap_side=gap_side):
                    diff_path = root / "diff.json"
                    match.run([cli, "diff", "-1", left, "-2", right,
                               "_synthetic", "-o", diff_path])
                    diff = json.loads(diff_path.read_text())
                    lines = diff[gap_side]["symbols"][0]["instructions"]
                    self.assertTrue(any(line.get("instruction") is None for line in lines))
                    with redirect_stdout(io.StringIO()) as output:
                        match.print_diff(diff, "_synthetic")
                    rendered = output.getvalue()
                    self.assertIn("RETAIL\n", rendered)
                    self.assertIn("REBUILT\n", rendered)
                    self.assertEqual(rendered.count("ret"), 2)
                    self.assertEqual(rendered.count("nop"), 1)

    def test_pinned_cli_reads_named_objects_without_game_files(self):
        if not (match.ROOT / "build/tools/bin/objdiff-cli").is_file():
            self.skipTest("Run make setup to include the objdiff integration check (required in CI)")
        cli, _ = match.objdiff()  # Verify the installed binary's pinned checksum.
        address = 0x401000
        original = b"\xe8" + struct.pack("<i", 0x402000 - address - 5) + b"\xc3"
        candidates = {
            "same": original,
            "wrong_call": b"\xe8" + struct.pack("<i", 0x403000 - address - 5) + b"\xc3",
            "wrong_size": original + b"\x90",
            "zero": b"\xcc" * len(original),
        }
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            units = []
            for name, code in candidates.items():
                target, base = f"{name}.target.obj", f"{name}.base.obj"
                write_function(root / target, "_synthetic", address, original)
                write_function(root / base, "_synthetic", address, code)
                units.append({"name": name, "target_path": target, "base_path": base})
            (root / "objdiff.json").write_text(json.dumps({
                "build_target": False, "build_base": False, "units": units}))
            result = subprocess.run([str(cli), "report", "generate", "-p", str(root),
                                     "-o", str(root / "report.json")],
                                    capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            report = json.loads((root / "report.json").read_text())
        scores = {unit["name"]: match.objdiff_percent(unit["functions"][0])
                  for unit in report["units"]}
        self.assertEqual(set(scores), set(candidates))
        self.assertEqual(scores["same"], 100.0)
        zero = next(unit for unit in report["units"] if unit["name"] == "zero")
        self.assertNotIn("fuzzy_match_percent", zero["functions"][0])
        self.assertEqual(scores["zero"], 0.0)
        # Every target object contributes, including repeated original addresses.
        native = match.objdiff_progress(report, [{"target_size": len(original),
                                                 "objects": [{} for _ in candidates]}])
        self.assertEqual(native["objdiff_total_code"], len(original) * len(candidates))
        self.assertEqual(native["objdiff_fuzzy_percent"], report["measures"]["fuzzy_match_percent"])
        # A 100% advisory score must never grant either negative a byte match.
        for name in ("wrong_call", "wrong_size", "zero"):
            row = ProgressTests().row(size=len(original), exact=candidates[name] == original)
            row["objdiff_percent"] = scores[name]
            self.assertEqual(match.progress([row], ProgressTests.target)["matched_code_bytes"], 0)


class InlinedInventoryTests(unittest.TestCase):
    inline = {"symbol": "?HashString@@YAIPAE@Z", "address": None, "size": None,
              "ctype": "u32 __cdecl (u8 *)"}
    target = {"image_base": "0x400000", "image_size": "0x10000", "sha256": "a" * 64,
              "text_va": "0x401000", "text_size": "0x1000"}

    def run_match(self, records, args=(), objects=None, import_definitions=None):
        with tempfile.TemporaryDirectory() as temp, ExitStack() as stack:
            root = Path(temp)
            (root / "config").mkdir()
            (root / "src").mkdir()
            (root / "src/saga.h").write_text("// fixture\n")
            (root / "src/externals.h").write_text("// API declarations\n")
            (root / "Makefile").write_text("# fixture\n")
            write_toolchain(root)
            (root / "tools/imports").mkdir(parents=True)
            for name, text in (import_definitions or {}).items():
                (root / "tools/imports" / name).write_text(text)
            pe = SimpleNamespace(imports=lambda: [], import_thunk=lambda _: None,
                                 read_va=lambda va, size: b"\xcc" * size,
                                 read_data=lambda va, size: b"\xcc" * size, sections=[
                {"name": ".text", "virtual_address": 0x1000, "virtual_size": 0x1000,
                 "raw_size": 0x1000, "characteristics": 0x20},
                {"name": ".data", "virtual_address": 0x3000, "virtual_size": 0x1000,
                 "raw_size": 0x200, "characteristics": 0x40}])
            for name, value in (("ROOT", root), ("OUT", root / "build/objdiff")):
                stack.enter_context(patch.object(match, name, value))
            for name, value in (("project", {"target": self.target}), ("load_symbols", records),
                                ("retail", pe), ("objdiff", ("unused", {"version": "fixture"})),
                                ("compiled_objects", objects or {})):
                stack.enter_context(patch.object(match, name, return_value=value))
            # The reproduced-data inputs compare the real objects and archives.
            stack.enter_context(patch.object(match, "reproduced_inputs", return_value=({}, {})))
            stack.enter_context(patch("sys.argv", ["match.py", *args]))
            output = stack.enter_context(redirect_stdout(io.StringIO()))
            self.assertEqual(match.main(), 0)
            report = json.loads((root / "build/objdiff/summary.json").read_text())
            return report, output.getvalue()

    def test_import_definitions_are_hashed_as_report_inputs(self):
        definitions = {name + ".def": "LIBRARY " + name + ".dll\nEXPORTS\n"
                       for name in ("binkw32", "other")}
        result, _ = self.run_match([], import_definitions=definitions)
        for name, text in definitions.items():
            self.assertEqual(result["inputs"]["tools/imports/" + name], match.digest(text.encode()))
        self.assertIn("src/externals.h", result["inputs"])

    def test_import_export_change_updates_fingerprint_without_changing_match_results(self):
        original = "LIBRARY binkw32.dll\nEXPORTS\n"
        revised = original + "    _BinkOpen@8\n"
        before, _ = self.run_match([], import_definitions={"binkw32.def": original})
        after, _ = self.run_match([], import_definitions={"binkw32.def": revised})
        self.assertEqual(set(before["inputs"]), set(after["inputs"]))
        changed = {name for name in before["inputs"]
                   if before["inputs"][name] != after["inputs"][name]}
        self.assertEqual(changed, {"tools/imports/binkw32.def"})
        self.assertEqual({k: v for k, v in before.items() if k != "inputs"},
                         {k: v for k, v in after.items() if k != "inputs"})

    def test_inlined_symbols_report_separately_without_increasing_coverage_or_function_counts(self):
        records = [{"symbol": "_code", "address": 0x401000, "size": 16, "ctype": ""},
                   {"symbol": "_data", "address": 0x403000, "size": 4, "ctype": "u32"}]
        baseline, _ = self.run_match(records)
        result, output = self.run_match([*records, self.inline])
        self.assertEqual(result["functions"], baseline["functions"])
        self.assertEqual(result["data"], baseline["data"])
        self.assertEqual(result["progress"], baseline["progress"])
        self.assertEqual(result["externals"], [])
        self.assertEqual(result["inputs"]["src/externals.h"], match.digest(b"// API declarations\n"))
        self.assertEqual(result["inlined"], [{"name": self.inline["symbol"],
                          "symbol": self.inline["symbol"], "address": None,
                          "ctype": self.inline["ctype"], "status": "inlined"}])
        self.assertIn("part of their callers", output)

    def test_inlined_function_selection_explains_caller_without_requiring_retail_or_tools(self):
        with patch.object(match, "project", return_value={"target": self.target}), \
                patch.object(match, "load_symbols", return_value=[self.inline]), \
                patch.object(match, "retail") as retail, patch.object(match, "objdiff") as objdiff, \
                patch("sys.argv", ["match.py", "--function", self.inline["symbol"]]):
            with self.assertRaisesRegex(ValueError, "part of its caller.*no standalone original address"):
                match.main()
            retail.assert_not_called()
            objdiff.assert_not_called()

    def test_match_cannot_treat_an_inlined_only_definition_as_addressable(self):
        obj = SimpleNamespace(defined_symbols=lambda: [{"name": self.inline["symbol"]}])
        with self.assertRaisesRegex(ValueError, "standalone definition has only an inlined mapping"):
            self.run_match([self.inline], objects={"src/accidental.cpp": obj})

    def test_recovered_standalone_copy_remains_selectable_by_name_or_address(self):
        standalone = dict(self.inline, address=0x401000, size=16)
        for selector in (self.inline["symbol"], "0x00401000"):
            with self.subTest(selector=selector):
                report, _ = self.run_match([standalone, self.inline], ["--function", selector])
                self.assertEqual(len(report["functions"]), 1)
                self.assertEqual(report["inlined"], [])
