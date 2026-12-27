"""Tests for the retail-unit tools (unitize, unitscore); no originals needed."""
import unittest

from tools.fix import unitize
from tools.matching import unitscore


class UnitizeTextTests(unittest.TestCase):
    def source(self, text, path="src/x.c"):
        return unitize.Source(path, text)

    def test_expand_takes_comments_semicolon_and_newline(self):
        text = "int a;\n\n// helper\n/* more */\nint f(void) { return 1; }\nint b;\n"
        source = self.source(text)
        start = text.index("int f")
        end = text.index("}") + 1
        a, b = source.expand(start, end)
        self.assertEqual(text[a:b], "// helper\n/* more */\nint f(void) { return 1; }\n")
        start = text.index("int b")
        a, b = source.expand(start, start + len("int b"))
        self.assertEqual(text[a:b], "int b;\n")

    def item(self, text, names, kind="function"):
        source = self.source(text)
        return unitize.Item(source, 0, len(text), kind, names)

    def test_prototype_and_extern_declaration(self):
        fn = self.item("// note\nstatic i32 __cdecl Foo(i32 a,\n    i32 b) {\n    return a;\n}\n", ["Foo"])
        self.assertEqual(unitize.prototype(fn), "static i32 __cdecl Foo(i32 a,\n    i32 b);\n")
        var = self.item("static f32 Table[4] = {1, 2, 3, 4};\n", ["Table"], "variable")
        self.assertEqual(unitize.extern_declaration(var), "extern f32 Table[4];\n")

    def test_helper_key_ignores_name_and_inline_spelling(self):
        a = self.item("static __inline f32 AFabs(f32 v) { return v; }\n", ["AFabs"])
        b = self.item("static __forceinline f32 BFabs(f32 v) {\n    return v;\n}\n", ["BFabs"])
        self.assertEqual(unitize.helper_key(a).replace(" ", ""), unitize.helper_key(b).replace(" ", ""))
        self.assertEqual(unitize.rename("x = BFabs(y) + BFabsX(z);", {"BFabs": "AFabs"}),
                         "x = AFabs(y) + BFabsX(z);")

    def test_refs_skip_comments_and_strings(self):
        fn = self.item('void F(void) { /* Gone */ G("Name"); // Other\n}\n', ["F"])
        self.assertEqual(fn.refs(), {"void", "G"})

    def test_render_groups_c_linkage(self):
        text = unitize.render_items([("int a;", True), ("int b;", True), ("struct S;", False)], True)
        self.assertEqual(text, 'extern "C" {\nint a;\nint b;\n}\nstruct S;\n')
        self.assertEqual(unitize.render_items([("int a;", True)], False), "int a;\n")

    def test_preprocessor_lines_keep_continuations(self):
        text = "#define A(x) \\\n  do { x; } \\\n  while (0)\nint y;\n#pragma pack()\n"
        self.assertEqual([m.group(0) for m in unitize.PREPROCESSOR.finditer(text)],
                         ["#define A(x) \\\n  do { x; } \\\n  while (0)\n", "#pragma pack()\n"])

    def test_cut_and_offsets(self):
        text = "0123456789"
        self.assertEqual(unitize.cut(text, [(2, 4), (6, 7)]), "0145789")
        self.assertEqual(unitize.offset_after_cut(text, [(2, 4), (6, 7)], 8), 5)
        self.assertEqual(unitize.tidy('a\nextern "C" {\n}\n\n\n\nb\n'), "a\n\nb\n")


class UnitizeRangeTests(unittest.TestCase):
    def test_range_or_address_from_unit_table(self):
        import tempfile
        from pathlib import Path
        self.assertEqual(unitize.parse_range("0x100-0x200"), (0x100, 0x200))
        self.assertEqual(unitize.parse_range("0x180"), (0x180, None))
        with tempfile.TemporaryDirectory() as directory:
            units = Path(directory, "units.csv")
            units.write_text("start,end,unit,inner_files\n0x100,0x200,src/legogame/a.c,\n"
                             "0x200,0x300,src/legogame/?0x200,\n")
            self.assertEqual(unitize.unit_for(0x180, units), (0x100, 0x200, "src/legogame/a.c", ""))
            with self.assertRaises(ValueError):
                unitize.unit_for(0x280, units)


class UnitScoreTests(unittest.TestCase):
    def test_range_from_text_or_unit_table(self):
        self.assertEqual(unitscore.parse_range("0x553700-0x557090"), (0x553700, 0x557090))
        lo, hi = unitscore.parse_range("0x401100")  # the config/units.csv row around it
        self.assertTrue(lo <= 0x401100 < hi)

    def test_compare_totals_and_exact_changes(self):
        before = {"_A": {"va": 0x10, "size": 100, "exact": True, "percent": 100.0},
                  "_B": {"va": 0x80, "size": 50, "exact": False, "percent": 50.0},
                  "_SubItemMenu": {"va": 0x90, "size": 10, "exact": True, "percent": 100.0}}
        after = {"_A": {"va": 0x10, "size": 100, "exact": False, "percent": 99.0},
                 "_B": {"va": 0x80, "size": 50, "exact": True, "percent": 100.0},
                 "_SubItemMenu": {"va": 0x90, "size": 10, "exact": False, "percent": 1.0}}
        summary = unitscore.compare(before, after, (0x0, 0x50), quiet=True)
        self.assertEqual(summary["all"], ((100, 125.0), (50, 149.0)))
        self.assertEqual(summary["unit"], ((100, 100.0), (0, 99.0)))
        self.assertEqual(summary["left"], ["A (100 B)"])
        self.assertEqual(summary["entered"], ["B (50 B)"])


if __name__ == "__main__":
    unittest.main()
