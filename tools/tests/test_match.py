"""Keep native objdiff similarity separate from exact original code coverage."""
from pathlib import Path
from contextlib import ExitStack, redirect_stdout
import colorsys
import io
import json
import math
import os
import re
import shutil
import struct
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from xml.etree import ElementTree
from unittest.mock import patch

from tools import linkorder, match
from tools.binary import write_function


class ProgressTests(unittest.TestCase):
    target = {"text_va": "0x401000", "text_size": "0x1000"}

    def row(self, address=0x401000, size=16, exact=True):
        return {"name": "f", "address": hex(address), "target_size": size,
                "exact_match": exact, "objdiff_percent": 100.0}

    def test_unmapped_code_stays_in_denominator(self):
        stats = match.progress([self.row()], self.target)
        self.assertEqual(stats["matched_code_bytes"], 16)
        self.assertEqual(stats["text_bytes"], 4096)
        self.assertEqual(stats["matching_percent"], 100 * 16 / 4096)

    def test_similarity_does_not_count_as_matching(self):
        stats = match.progress([self.row(exact=False)], self.target)
        self.assertEqual(stats["matching_percent"], 0)
        self.assertEqual(stats["mapped_code_bytes"], 16)

    def test_fuzzy_coverage_without_padding_uses_original_text_denominator(self):
        row = self.row(exact=False)
        row["objects"] = [{"objdiff_percent": 50.0}]
        stats = match.progress([row], self.target)
        self.assertEqual(stats["fuzzy_coverage_percent"], 100 * 8 / 4096)
        self.assertEqual(stats["matching_percent"], 0)

    def test_fuzzy_denominator_excludes_only_padding_text_data_and_import_thunks(self):
        row = self.row(exact=False)
        row["objects"] = [{"objdiff_percent": 50.0}]
        padding = [{"address": 0x401010, "size": 6, "exact": False}]
        data = [{"address": "0x401100", "target_size": 90}, {"address": "0x403000", "target_size": 50}]
        externals = [{"kind": "import thunk", "address": "0x401200", "size": 6},
                     {"kind": "import slot", "address": "0x403100", "size": 4}]
        stats = match.progress([row], self.target, padding, data, externals)
        self.assertEqual(stats["fuzzy_denominator_bytes"], 4096 - 6 - 90 - 6)
        self.assertEqual(stats["fuzzy_text_data_bytes"], 90)
        self.assertEqual(stats["fuzzy_coverage_percent"], 100 * 8 / (4096 - 6 - 90 - 6))
        self.assertEqual(stats["matching_with_padding_percent"], 100 * 0 / 4096)

    def test_fuzzy_aliases_count_once_at_least_similar_score(self):
        first = self.row(exact=False)
        first["objects"] = [{"objdiff_percent": 80.0}]
        alias = self.row(exact=False)
        alias["objects"] = [{"objdiff_percent": 60.0}]
        overlap = self.row(address=0x401008, exact=False)
        overlap["objects"] = [{"objdiff_percent": 40.0}]
        stats = match.progress([first, alias, overlap], self.target)
        self.assertAlmostEqual(stats["fuzzy_coverage_percent"],
                               100 * (8 * .6 + 8 * .4 + 8 * .4) / 4096)

    def test_fuzzy_match_scores_the_copy_the_linker_keeps(self):
        row = self.row(exact=False)
        row["objects"] = [{"objdiff_percent": 75.0}, {"objdiff_percent": 25.0}]
        stats = match.progress([row], self.target)
        self.assertEqual(stats["fuzzy_coverage_percent"], 100 * 12 / 4096)

    def test_aliases_and_overlaps_are_counted_once(self):
        stats = match.progress([self.row(), self.row(), self.row(0x401008)], self.target)
        self.assertEqual(stats["mapped_code_bytes"], 24)
        self.assertEqual(stats["matched_code_bytes"], 24)

    def test_functions_count_once_per_address_and_split_game_from_library(self):
        def named(address, size=8, exact=True, units=("src/a.cpp",)):
            return {**self.row(address, size, exact), "units": list(units)}
        rows = [named(0x401000), named(0x401000, None, False, ()),          # a function and its unsized alias
                named(0x401010, exact=False), named(0x401020, exact=False, units=()),
                named(0x401030, units=("lib/libcmt.lib/a.obj",)),
                named(0x401040, None, False, ())]                           # a label without an extent
        self.assertEqual(match.function_counts(rows),
                         {"functions": 4, "exact_functions": 2, "game_functions": 3, "exact_game_functions": 1,
                          "differing_game_functions": 1, "unwritten_game_functions": 1,
                          "library_functions": 1, "exact_library_functions": 1})
        stats = match.progress(rows, self.target)
        self.assertEqual((stats["mapped_functions"], stats["matched_functions"]), (6, 2))
        with tempfile.TemporaryDirectory() as temp, patch.object(match, "ROOT", Path(temp)):
            path = Path(temp) / "README.md"
            path.write_text("<!-- matching-badge -->old<!-- /matching-badge -->\n\n"
                            "<!-- mapping-badge -->old<!-- /mapping-badge -->\n")
            match.update_badge({**stats, "mapping_code_percent": 90, "mapping_file_backed_data_percent": 40,
                                "mapping_zero_fill_data_percent": 5, "game_functions": 14214,
                                "exact_game_functions": 13976, "differing_game_functions": 180,
                                "unwritten_game_functions": 58, "library_functions": 1588})
            text = path.read_text()
            self.assertIn("byte-identical functions (linked libraries included). One differing", text)
            self.assertIn("**Functions**\n\n- **13,976 of 14,214** game functions are byte-identical (98.32%)\n"
                          "- 180 still differ\n- 58 are not written yet\n- 1,588 library functions are not "
                          "counted\n\n**Identified in the executable**\n\n", text)
            self.assertNotIn("functions-exact", text)

    def test_unknown_boundaries_do_not_contribute(self):
        stats = match.progress([self.row(size=None, exact=False)], self.target)
        self.assertEqual(stats["mapped_code_bytes"], 0)
        self.assertEqual(stats["matched_functions"], 0)

    def test_outside_code_section_is_rejected(self):
        for address in (0x400fff, 0x401fff, 0x402000):
            with self.subTest(address=address), self.assertRaisesRegex(ValueError, "outside original"):
                match.progress([self.row(address)], self.target)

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
            marker = "<!-- matching-badge -->old<!-- /matching-badge -->"
            mapping_marker = "<!-- mapping-badge -->old<!-- /mapping-badge -->"
            build_badge = "[![build](https://example.com/build.svg)](https://example.com/build)"
            path.write_text("before\n" + marker + " " + build_badge + "\n\n" + mapping_marker + "\nafter\n")
            stats = {"fuzzy_coverage_percent": 1.29352, "matching_percent": 0.012733,
                     "mapping_code_percent": 24.9999, "mapping_file_backed_data_percent": 25,
                     "mapping_zero_fill_data_percent": 75, "layout_match_percent": 91.9399}
            match.update_badge(stats)
            updated = path.read_text()
            self.assertTrue(updated.startswith("before\n"))
            self.assertTrue(updated.endswith("\nafter\n"))
            self.assertIn("<!-- matching-badge -->\n" + badge_img("fuzzy-code-match", "1.294%", "fuzzy match") + " "
                          + badge_img("exact", "0.013%", "exact match") + " "
                          + badge_img("layout", "91.940%", "layout match")
                          + "<!-- /matching-badge --> " + build_badge, updated)
            self.assertNotIn("img.shields.io/badge/", updated)
            badges = sorted(path.name for path in (Path(temp) / "docs/badges").iterdir())
            self.assertEqual(badges, ["exact.svg", "fuzzy-code-match.svg", "layout.svg"])
            # The details are folded; their numbers are cut off after two decimals, never rounded up.
            self.assertIn("<!-- mapping-badge -->\n<details>\n<summary>What the numbers mean, and more detail"
                          "</summary>\n\n**The badges**\n\n- *Fuzzy match*: ", updated)
            self.assertIn("\n- *Exact match*: the share of all code, by size, in byte-identical functions. One "
                          "differing instruction makes a whole function not exact.\n"
                          "- *Layout match*: the share of all functions, by count, that are followed by the same "
                          "function, at the same distance, as in the original. At 100% all code stands where the "
                          "original has it.\n\n"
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
            path.write_text("<!-- matching-badge -->old<!-- /matching-badge -->\n\n"
                            "<!-- mapping-badge -->old<!-- /mapping-badge -->\n")
            for value in (0, 60.5, 99.9996, 100):
                with self.subTest(value=value):
                    match.update_badge({"fuzzy_coverage_percent": value, "matching_percent": value,
                                        "mapping_code_percent": value, "mapping_file_backed_data_percent": value,
                                        "mapping_zero_fill_data_percent": value, "layout_match_percent": value})
                    color = match.badge_color(value)
                    for svg in (Path(temp) / "docs/badges").glob("*.svg"):
                        self.assertIn(f'fill="#{color}"', svg.read_text())
                        # 100.000 is shown only when nothing is missing.
                        shown = "99.999" if value == 99.9996 else f"{value:.3f}"
                        self.assertIn(f">{shown}%</text>", svg.read_text())

    @staticmethod
    def hue(value):
        rgb = bytes.fromhex(match.badge_color(value))
        return colorsys.rgb_to_hls(*(channel / 255 for channel in rgb))[0] * 360

    def test_badge_stops_are_shields_named_colours(self):
        self.assertEqual(match.BADGE_STOPS, ((50, "e05d44"), (80, "fe7d37"), (100, "44cc11")))
        for value, color in ((0, "e05d44"), (50, "e05d44"), (80, "fe7d37"), (100, "44cc11"),
                             (99.9996, match.badge_color(99.999))):  # displayed as 99.999
            with self.subTest(value=value):
                self.assertEqual(match.badge_color(value), color)
        self.assertEqual({match.badge_color(step / 10) for step in range(501)}, {"e05d44"})

    def test_badge_hue_rises_from_50(self):
        hues = [self.hue(step / 10) for step in range(500, 1001)]
        # Rounding to 8-bit channels moves a hue by a fraction of a degree, no more.
        for lower, higher in zip(hues, hues[1:]):
            self.assertGreater(higher, lower - 0.5)
        key = [self.hue(value) for value in (50, 65, 80, 90, 95, 100)]
        self.assertEqual(key, sorted(set(key)))

    def test_badge_orange_to_green_passes_through_yellow(self):
        # OKLCH along the shorter hue arc keeps the chroma up; OKLab would go through olive.
        r, g, b = bytes.fromhex(match.badge_color(90))
        self.assertTrue(r > 0xb0 and g > 0x90 and b < 0x20, match.badge_color(90))

    def test_badge_text_stays_readable(self):
        for step in range(1001):
            with self.subTest(value=step / 10):
                rgb = bytes.fromhex(match.badge_color(step / 10))
                self.assertGreaterEqual(match.contrast(rgb, match.BADGE_TEXT), 4.5)
        self.assertEqual(match.contrast((255, 255, 255), (0, 0, 0)), 21)


def badge_img(name, message, label=""):
    width = re.search(r'width="(\d+)"', match.badge_svg(message, "000000", label)).group(1)
    alt = f"{label}: {message}" if label else message
    return f'<img src="docs/badges/{name}.svg" alt="{alt}" width="{width}" height="28">'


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


class BadgeSvgTests(unittest.TestCase):
    def test_layout_follows_shields_for_the_badge(self):
        svg = match.badge_svg("94.207%", "ffc200", "fuzzy code match")
        root = ElementTree.fromstring(svg)
        ns = "{http://www.w3.org/2000/svg}"
        self.assertEqual((root.get("width"), root.get("height")), ("232", "28"))
        self.assertEqual(root.get("aria-label"), "FUZZY CODE MATCH: 94.207%")
        self.assertEqual(root.find(ns + "title").text, "FUZZY CODE MATCH: 94.207%")
        label_rect, message_rect = root.iter(ns + "rect")
        self.assertEqual((label_rect.get("width"), label_rect.get("fill")), ("148", "#555"))
        self.assertEqual((message_rect.get("x"), message_rect.get("width"), message_rect.get("fill")),
                         ("148", "84", "#ffc200"))
        label, message = root.iter(ns + "text")
        # badge-maker: (anafanafo width | 0) + 1.25 per character, centred, at ten times the scale.
        self.assertEqual((label.text, label.get("textLength"), label.get("x"), label.get("fill")),
                         ("FUZZY CODE MATCH", "1240", "740", None))
        self.assertEqual((message.text, message.get("textLength"), message.get("x"), message.get("fill"),
                          message.get("font-weight")), ("94.207%", "597.5", "1900", "#1a1a1a", "bold"))

    def test_message_only_badge(self):
        root = ElementTree.fromstring(match.badge_svg("100.000%", match.badge_color(100)))
        ns = "{http://www.w3.org/2000/svg}"
        self.assertEqual(root.get("width"), "92")
        (rect,) = root.iter(ns + "rect")
        self.assertEqual((rect.get("x"), rect.get("fill")), (None, "#44cc11"))
        (text,) = root.iter(ns + "text")
        self.assertEqual((text.text, text.get("x"), text.get("textLength")), ("100.000%", "460", "680"))

    def test_badges_are_deterministic(self):
        stats = {"fuzzy_coverage_percent": 94.20712, "matching_percent": 60.5449,
                 "mapping_code_percent": 99.99988, "mapping_file_backed_data_percent": 95.6388,
                 "mapping_zero_fill_data_percent": 97.7124}
        readme = ("<!-- matching-badge -->old<!-- /matching-badge -->\n\n"
                  "<!-- mapping-badge -->old<!-- /mapping-badge -->\n")
        first = match.render_badges(stats, readme)
        match.badge_color.cache_clear()
        self.assertEqual(match.render_badges(dict(stats), readme), first)
        for name, svg in first[1].items():
            with self.subTest(name=name):
                ElementTree.fromstring(svg)
                self.assertTrue(svg.endswith("</svg>\n"))


class TextCoverageTests(unittest.TestCase):
    target = {"text_va": "0x401000", "text_size": "0x1000"}

    def row(self, address=0x401000, size=16, exact=True):
        return {"name": "f", "address": hex(address), "target_size": size,
                "exact_match": exact, "objects": []}

    def test_categories_partition_original_text_and_preserve_strict_denominator(self):
        rows = [self.row(), self.row(0x401008, exact=False)]
        glue = [{"kind": "import thunk", "address": "0x401040", "size": 6}]
        stats = match.text_coverage(rows, self.target, glue)
        self.assertEqual(stats["exact_reconstruction_bytes"], 16)
        self.assertEqual(stats["mapped_not_exact_bytes"], 8)
        self.assertEqual(stats["excluded_import_glue_bytes"], 6)
        self.assertEqual(stats["unclassified_text_bytes"], 4096 - 24 - 6)
        self.assertEqual(stats["strict_original_text_exact_percent"],
                         match.progress(rows, self.target)["matching_percent"])
        self.assertEqual(stats["strict_original_text_denominator_bytes"], 4096)
        self.assertEqual(stats["reconstruction_scope_denominator_bytes"], 4090)
        self.assertEqual(stats["mapped_scope_denominator_bytes"], 24)

    def test_duplicate_aliases_and_import_slots_do_not_inflate_categories(self):
        row = self.row()
        thunk = {"kind": "import thunk", "address": "0x401040", "size": 6}
        slot = {"kind": "import slot", "address": "0x405000", "size": 4}
        stats = match.text_coverage([row, row], self.target, [thunk, thunk, slot])
        self.assertEqual(stats["mapped_reconstruction_bytes"], 16)
        self.assertEqual(stats["excluded_import_glue_bytes"], 6)

    def test_unknown_boundaries_and_padding_stay_unclassified(self):
        stats = match.text_coverage([self.row(size=None, exact=False)], self.target)
        self.assertEqual(stats["unclassified_text_bytes"], 4096)
        self.assertEqual(stats["mapped_scope_exact_percent"], 0)
        self.assertIn("unproven padding", stats["qualification"])

    def test_data_inside_text_is_classified_without_function_credit(self):
        rows = [self.row()]
        tables = [self.row(0x401100, 64), self.row(0x401200, 32, exact=False), self.row(0x405000, 8)]
        stats = match.text_coverage(rows, self.target, (), (), tables)
        self.assertEqual(stats["text_data_bytes"], 96)
        self.assertEqual(stats["exact_text_data_bytes"], 64)
        self.assertEqual(stats["unclassified_text_bytes"], 4096 - 16 - 96)
        self.assertEqual(stats["exact_reconstruction_bytes"], 16)
        with self.assertRaisesRegex(ValueError, "overlaps"):
            match.text_coverage(rows, self.target, (), (), [self.row(0x401008, 16)])

    def test_invalid_or_overlapping_categories_are_rejected(self):
        for address in (0x400fff, 0x401fff, 0x402000):
            with self.subTest(address=address), self.assertRaisesRegex(ValueError, "outside original"):
                match.text_coverage([self.row(address)], self.target)
        with self.assertRaisesRegex(ValueError, "overlap"):
            match.text_coverage([self.row()], self.target,
                                [{"kind": "import thunk", "address": "0x401008", "size": 6}])

    def test_report_emits_additive_categories_without_changing_legacy_progress(self):
        result, _ = InlinedInventoryTests().run_match([])
        stats = result["text_coverage"]
        self.assertEqual(stats["original_text_bytes"], 4096)
        self.assertEqual(stats["unclassified_text_bytes"], 4096)
        self.assertEqual(stats["strict_original_text_exact_percent"],
                         result["progress"]["matching_percent"])


class PaddingTests(unittest.TestCase):
    target = {"text_va": "0x401000", "text_size": "0x1000"}

    def row(self, address, size, exact=True):
        return {"name": "f", "address": hex(address), "target_size": size, "exact_match": exact}

    def reader(self, image):
        return lambda va, size: bytes(image[va - 0x401000:va - 0x401000 + size])

    def test_int3_and_nop_fill_between_functions_is_padding_exact_after_exact_function(self):
        image = bytearray(b"\xc3" * 0x1000)
        image[0x0c:0x10] = b"\xcc" * 4
        image[0x1d:0x20] = b"\x8d\x49\x00"
        rows = [self.row(0x401000, 12), self.row(0x401010, 13, exact=False), self.row(0x401020, 16)]
        runs = match.padding_runs(rows, self.target, self.reader(image))
        self.assertEqual(runs, [{"address": 0x40100c, "size": 4, "exact": True},
                                {"address": 0x40101d, "size": 3, "exact": False}])
        stats = match.progress(rows, self.target, runs)
        self.assertEqual(stats["matched_code_bytes"], 28)
        self.assertEqual(stats["matched_padding_bytes"], 4)
        self.assertEqual(stats["matched_code_with_padding_bytes"], 32)
        self.assertEqual(stats["padding_bytes"], 7)
        self.assertEqual(stats["matching_percent"], 100 * 28 / 4096)
        self.assertEqual(stats["matching_with_padding_percent"], 100 * 32 / 4096)
        coverage = match.text_coverage(rows, self.target, (), runs)
        self.assertEqual(coverage["alignment_padding_bytes"], 7)
        self.assertEqual(coverage["exact_alignment_padding_bytes"], 4)
        self.assertEqual(coverage["unclassified_text_bytes"], 4096 - 41)
        self.assertEqual(coverage["unclassified_non_padding_text_bytes"], 4096 - 48)
        self.assertEqual(coverage["strict_original_text_exact_percent"], stats["matching_percent"])

    def test_code_long_unaligned_or_unbounded_gaps_are_not_padding(self):
        image = bytearray(b"\xcc" * 0x1000)
        image[0x0d] = 0xc3  # a byte of code in the gap
        cases = [
            [self.row(0x401000, 12), self.row(0x401010, 16)],         # code inside the fill
            [self.row(0x401020, 4), self.row(0x401040, 16)],          # 28 bytes: longer than alignment
            [self.row(0x401050, 4), self.row(0x401057, 16)],          # next start not aligned
            [self.row(0x401050, 4), self.row(0x40105c, 16)],          # 8 bytes: not shorter than 4-alignment
            [self.row(0x401070, 4)],                                  # no following extent
        ]
        for rows in cases:
            with self.subTest(rows=rows):
                self.assertEqual(match.padding_runs(rows, self.target, self.reader(image)), [])

    def test_fill_before_a_less_aligned_start_is_padding_shorter_than_its_alignment(self):
        image = bytearray(b"\xcc" * 0x100)
        rows = [self.row(0x401000, 0x51), self.row(0x401054, 16)]  # 3 bytes before a 4-aligned start
        self.assertEqual(match.padding_runs(rows, self.target, self.reader(image)),
                         [{"address": 0x401051, "size": 3, "exact": True}])

    def test_padding_after_import_glue_or_mixed_aliases_is_not_exact(self):
        image = bytearray(b"\xcc" * 0x1000)
        thunk = {"kind": "import thunk", "address": "0x401000", "size": 6}
        runs = match.padding_runs([self.row(0x401010, 16)], self.target, self.reader(image), [thunk])
        self.assertEqual(runs, [{"address": 0x401006, "size": 10, "exact": False, "glue": True}])
        rows = [self.row(0x401000, 12), self.row(0x401004, 8, exact=False), self.row(0x401010, 4)]
        self.assertEqual(match.padding_runs(rows, self.target, self.reader(image)),
                         [{"address": 0x40100c, "size": 4, "exact": False}])

    def test_fill_before_data_in_text_is_padding_and_data_elsewhere_is_ignored(self):
        image = bytearray(b"\xcc" * 0x1000)
        thunk = {"kind": "import thunk", "address": "0x401006", "size": 6}
        table = self.row(0x401010, 28)
        runs = match.padding_runs([], self.target, self.reader(image), [thunk], [table, self.row(0x501000, 4)])
        self.assertEqual(runs, [{"address": 0x40100c, "size": 4, "exact": False, "glue": True}])
        runs = match.padding_runs([self.row(0x401030, 4)], self.target, self.reader(image), (), [table])
        self.assertEqual(runs, [{"address": 0x40102c, "size": 4, "exact": True}])

    def test_fillers_must_be_whole(self):
        self.assertTrue(match.is_padding(b"\xcc\x8b\xff\x8d\xa4\x24\x00\x00\x00\x00"))
        self.assertFalse(match.is_padding(b"\x8d\x49"))
        self.assertFalse(match.is_padding(b""))

    def test_badge_uses_the_readme_exact_measure_when_reported(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(match, "ROOT", Path(temp)):
            path = Path(temp) / "README.md"
            path.write_text("<!-- matching-badge -->old<!-- /matching-badge -->\n\n"
                            "<!-- mapping-badge -->old<!-- /mapping-badge -->\n")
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

    def test_exact_match_credits_text_data_and_leaves_import_glue_out(self):
        rows = [self.row(0x401010, 16), self.row(0x401020, 16, exact=False)]
        thunk = {"kind": "import thunk", "address": "0x401000", "size": 6}
        padding = [{"address": 0x401006, "size": 10, "exact": False, "glue": True}]
        data = [{"address": "0x401100", "target_size": 32, "exact_match": True},
                {"address": "0x401200", "target_size": 8, "exact_match": False}]
        stats = match.progress(rows, self.target, padding, data, [thunk, {"kind": "import slot", "size": 4}])
        self.assertEqual(stats["import_thunk_bytes"], 16)
        self.assertEqual(stats["exact_match_bytes"], 16 + 32)
        self.assertEqual(stats["exact_match_total_bytes"], 4096 - 16)
        self.assertEqual(stats["exact_match_percent"], 100 * 48 / (4096 - 16))
        self.assertEqual(stats["matching_with_padding_percent"], 100 * 16 / 4096)

    def test_exact_match_reads_100_when_nothing_differs(self):
        thunk = {"kind": "import thunk", "address": "0x401000", "size": 6}
        padding = [{"address": 0x401006, "size": 10, "exact": False, "glue": True}]
        target = {"text_va": "0x401000", "text_size": 64}
        data = [{"address": "0x401020", "target_size": 32, "exact_match": True}]
        stats = match.progress([self.row(0x401010, 16)], target, padding, data, [thunk])
        self.assertEqual(stats["exact_match_percent"], 100)


class DataPaddingTests(unittest.TestCase):
    sections = [{"name": ".text", "virtual_address": 0x1000, "virtual_size": 0x1000, "raw_size": 0x1000,
                 "characteristics": 0x60000020},
                {"name": ".rdata", "virtual_address": 0x2000, "virtual_size": 0x100, "raw_size": 0x100,
                 "characteristics": 0x40000040},
                {"name": ".data", "virtual_address": 0x3000, "virtual_size": 0x1000, "raw_size": 0x100,
                 "characteristics": 0xc0000040}]

    def reader(self, image):
        return lambda va, size: bytes(image.get(va + i, 0) for i in range(size))

    def test_zero_fill_before_an_aligned_extent_is_padding(self):
        rows = [(0x402000, 5), (0x402008, 4), (0x40200c, 2), (0x402010, 4)]
        runs = match.data_padding_runs(rows, self.sections, 0x400000, self.reader({}))
        self.assertEqual(runs, [{"address": 0x402005, "size": 3}, {"address": 0x40200e, "size": 2}])
        runs = match.data_padding_runs([(0x403200, 5), (0x403208, 4)], self.sections, 0x400000, self.reader({}))
        self.assertEqual(runs, [{"address": 0x403205, "size": 3}])  # zero-fill storage has the same gaps

    def test_a_longer_gap_needs_the_alignment_of_the_section_behind_it(self):
        rows = [(0x402000, 4), (0x402010, 4)]
        for alignments, expected in (({}, []), ({0x402010: 8}, []),
                                     ({0x402010: 16}, [{"address": 0x402004, "size": 12}])):
            with self.subTest(alignments=alignments):
                self.assertEqual(match.data_padding_runs(rows, self.sections, 0x400000, self.reader({}),
                                                         alignments), expected)

    def test_nonzero_long_or_unbounded_storage_is_not_padding(self):
        cases = [
            ([(0x402000, 5), (0x402008, 4)], {0x402006: 1}),   # a nonzero byte in the gap
            ([(0x402000, 4), (0x402008, 4)], {}),              # four bytes: could be an object
            ([(0x402000, 5), (0x402007, 4)], {}),              # next start not aligned
            ([(0x402000, 5)], {}),                             # nothing follows
            ([(0x401000, 5), (0x401008, 4)], {}),              # code
        ]
        for rows, image in cases:
            with self.subTest(rows=rows):
                self.assertEqual(match.data_padding_runs(rows, self.sections, 0x400000, self.reader(image)), [])

    def test_identified_sentence_counts_padding_and_names_the_shares(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(match, "ROOT", Path(temp)):
            path = Path(temp) / "README.md"
            path.write_text("<!-- matching-badge -->old<!-- /matching-badge -->\n\n"
                            "<!-- mapping-badge -->old<!-- /mapping-badge -->\n")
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


class ReproducedDataTests(unittest.TestCase):
    def test_each_byte_counts_in_its_strongest_class(self):
        storage = {"file_backed_data": [(0x100, 0x140)], "zero_fill_data": [(0x140, 0x180)]}
        classes = {"exact": [(0x100, 8)], "library": [(0x104, 12)], "linker": [(0x10c, 6)],
                   "different_padding": [(0x110, 4)],
                   "different": [(0x114, 4)], "undefined": [(0x100, 0x20), (0x140, 0x10)],
                   "padding": [(0x120, 2)]}
        result = match.reproduced_data(storage, classes)
        self.assertEqual([result[f"reproduced_file_backed_data_{name}_bytes"] for name, _ in match.REPRODUCED_CLASSES],
                         [8, 8, 2, 2, 4, 8, 2, 30])
        self.assertEqual(result["reproduced_file_backed_data_bytes"], 18)
        # The 2 gap bytes are left out of the total: 18 of 62 scored bytes.
        self.assertEqual(result["reproduced_file_backed_data_gap_bytes"], 2)
        self.assertEqual(result["reproduced_file_backed_data_total_bytes"], 62)
        self.assertAlmostEqual(result["reproduced_file_backed_data_percent"], 100 * 18 / 62)
        self.assertEqual(result["reproduced_zero_fill_data_undefined_bytes"], 16)
        self.assertEqual(result["reproduced_zero_fill_data_unidentified_bytes"], 48)

    def test_address_named_code_is_reported_apart(self):
        target = {"text_va": "0x401000", "text_size": "0x100"}
        records = [{"address": 0x401000, "size": 0x40, "symbol": "_NuRand"},
                   {"address": 0x401040, "size": 0x20, "symbol": "_fun_00401040"},
                   {"address": 0x500000, "size": 4, "symbol": "_dat_00500000"}]
        result = match.code_name_progress(records, target)
        self.assertEqual((result["mapping_code_named_bytes"], result["mapping_code_address_named_bytes"],
                          result["mapping_code_address_named_functions"]), (0x40, 0x20, 1))


class ObjdiffProgressTests(unittest.TestCase):
    def functions(self, copies=1):
        return [{"target_size": 16, "objects": [{} for _ in range(copies)]},
                {"target_size": 1000, "objects": []},
                {"target_size": None, "objects": []}]

    def test_native_metric_is_preserved_with_its_compared_code_denominator(self):
        for total in (16, "16"):
            with self.subTest(total=total):
                report = {"measures": {"fuzzy_match_percent": 64.125, "total_code": total}}
                self.assertEqual(match.objdiff_progress(report, self.functions()),
                                 {"objdiff_fuzzy_percent": 64.125, "objdiff_total_code": 16})

    def test_each_comparison_copy_counts_toward_native_denominator(self):
        report = {"measures": {"fuzzy_match_percent": 75.0, "total_code": "32"}}
        self.assertEqual(match.objdiff_progress(report, self.functions(copies=2))["objdiff_total_code"], 32)
        with self.assertRaisesRegex(ValueError, "differs from compared original extents 16"):
            match.objdiff_progress(report, self.functions())

    def test_omitted_proto_scalar_means_zero_for_aggregate_and_function(self):
        self.assertEqual(match.objdiff_percent({"name": "_different"}), 0.0)
        report = {"measures": {"total_code": "16"}}
        self.assertEqual(match.objdiff_progress(report, self.functions())["objdiff_fuzzy_percent"], 0.0)

    def test_no_comparison_objects_has_zero_fuzzy_progress(self):
        expected = {"objdiff_fuzzy_percent": 0.0, "objdiff_total_code": 0}
        self.assertEqual(match.objdiff_progress(None, self.functions(copies=0)), expected)
        self.assertEqual(match.objdiff_progress({"measures": {}}, []), expected)

    def test_missing_or_invalid_measures_are_rejected_when_comparisons_exist(self):
        for report in (None, {}, [], {"measures": None}, {"measures": []}, {"measures": 1}):
            with self.subTest(report=report), self.assertRaisesRegex(ValueError, "contain measures"):
                match.objdiff_progress(report, self.functions())

    def test_invalid_native_percentages_are_rejected(self):
        for value in (None, True, "75", -1, 101, 10 ** 1000, float("nan"), float("inf")):
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, "finite percentage"):
                match.objdiff_progress({"measures": {"total_code": "16", "fuzzy_match_percent": value}},
                                       self.functions())

    def test_invalid_or_inconsistent_native_totals_are_rejected(self):
        for total in (None, True, -1, 16.0, "", "-16", "0x10", "16.0", [], " 16"):
            with self.subTest(total=total), self.assertRaisesRegex(ValueError, "nonnegative integer"):
                match.objdiff_progress({"measures": {"total_code": total}}, self.functions())
        for measures in ({}, {"total_code": "15"}, {"total_code": "17"}):
            with self.subTest(measures=measures), self.assertRaisesRegex(ValueError, "compared original extents"):
                match.objdiff_progress({"measures": measures}, self.functions())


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


class CommittedReportTests(unittest.TestCase):
    def test_matching_json_drops_hashes_and_copies_and_writes_one_row_per_line(self):
        copy = {"unit": "src/a.cpp", "exact_match": True, "target_sha256": "a" * 64, "base_sha256": "a" * 64,
                "comparison_unit": "00401000-0123456789ab", "objdiff_percent": 100.0}
        rows = [{"name": name, "symbol": "_" + name, "address": f"0x{va:08x}", "units": ["src/a.cpp"],
                 "target_size": 16, "exact_match": True, "objects": [copy], "status": "exact",
                 "objdiff_percent": 100.0} for name, va in (("a", 0x401000), ("b", 0x401010))]
        report = {"format_version": 3, "inputs": {"Makefile": "b" * 64}, "objects": {"build/a.obj": "c" * 64},
                  "functions": rows, "data": [dict(rows[0], objects=[])], "externals": [],
                  "data_member_proof": {"inputs": {}}, "progress": {"matched_functions": 2}}
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "matching.json"
            match.write_committed(path, report)
            text = path.read_text()
        written = json.loads(text)
        self.assertEqual(written, match.committed(report))
        self.assertEqual(list(written), ["format_version", "functions", "data", "externals", "progress"])
        self.assertNotIn("sha256", text)
        self.assertEqual(written["functions"][0], {k: v for k, v in rows[0].items() if k != "objects"})
        self.assertEqual(report["functions"][0]["objects"], [copy])  # the full report is not changed
        lines = text.splitlines()
        self.assertIn("    " + json.dumps(written["functions"][1]), lines)
        self.assertEqual(sum(line.lstrip().startswith('{"name"') for line in lines), 3)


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
            (root / "config/toolchain.json").write_text('{"version": "fixture"}')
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
