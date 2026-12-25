"""Tests for the source oddity inventory (tools/scan/oddscan.py); no build or originals needed."""
import unittest

from tools.scan import oddscan

UNIT = r'''
#pragma const_seg(".rdata$Name")
static const char Name[5] = "name";
#pragma const_seg()
#define LOCAL_LIMIT 4
#define CALL_BARE() ((void(__cdecl *)())Target)()
#undef LOCAL_LIMIT
typedef struct THING_VIEW_PC {
    i32 unknown_10;
} THING_VIEW_PC;
STATIC_ASSERT(offsetof(THING_VIEW_PC, unknown_10) == 0);
enum { MODE_0x10 = 16, MODE_OTHER };
typedef enum NAMED_MODE { NAMED_IDLE, NAMED_RUN = 5 } NAMED_MODE;

#ifdef __cplusplus
extern "C" {
#endif
    __declspec(noinline) i32 __cdecl Helper_candidate(GAMEOBJECT *object) {
        extern i32 SomeGlobal; // MATCH-EXCEPTION: keeps the reload
        volatile i32 copy = 0;
        "// not a comment";
        if (object->state == 3 || object->state == 7) {
            goto done;
        }
        switch (object->state) {
            case 9:
                break;
        }
        object->flags |= 0x40;
        if ((object->flags & 0x80) != 0 && object->count > 12) {
            object->flags &= ~0x6;
        }
        object->state = NAMED_RUN;
        (void)copy;
        return *(i32 *)((u8 *)object + 0x50); /* TODO: retail reads 0x4a1230 */
    done:
        return 0;
    }
#ifdef __cplusplus
}
#endif
'''


class OddScanTests(unittest.TestCase):
    def setUp(self):
        oddscan.FileScan._shared_constants = {}
        self.scan = oddscan.FileScan("src/legoapi/thing.c", UNIT)

    def lines(self, cls):
        return [line for line, _ in self.scan.findings[cls]]

    def test_pragma_once_is_not_an_oddity(self):
        scan = oddscan.FileScan("src/legoapi/thing.h", "/* Thing. */\n\n#pragma once\n\n#pragma other\n")
        self.assertEqual(scan.counts["pragma-other"], 1)
        self.assertNotIn("once", scan.pragmas)

    def test_lex_separates_comments_and_strings(self):
        code, comments = oddscan.lex('a = "x // y"; // z\n/* b\nc */ d;\n')
        self.assertNotIn("//", code.split("\n")[0].split(";")[0])
        self.assertEqual(comments[0], ["// z"])
        self.assertEqual(comments[1], ["/* b"])
        self.assertEqual(code.split("\n")[2].strip(), "d;")

    def test_directives(self):
        self.assertEqual(self.scan.counts["pragma-seg"], 2)
        self.assertEqual(self.scan.pragmas["const_seg"], 2)
        self.assertEqual(self.scan.counts["define-in-unit"], 2)
        self.assertEqual(self.scan.counts["define-prototype"], 1)
        self.assertEqual(self.scan.counts["undef-in-unit"], 1)
        self.assertEqual(oddscan.FileScan._shared_constants["LOCAL_LIMIT"], 4)

    def test_steering_and_markers(self):
        self.assertEqual(self.scan.counts["noinline"], 1)
        self.assertEqual(self.scan.counts["candidate-name"], 1)
        self.assertEqual(self.scan.counts["goto"], 1)
        self.assertEqual(self.scan.counts["volatile-local"], 1)
        self.assertEqual(self.scan.counts["local-extern"], 1)
        self.assertEqual(self.scan.counts["void-cast"], 1)
        self.assertEqual(self.scan.counts["raw-offset"], 1)
        self.assertEqual(self.scan.findings["match-exception"][0][1], "keeps the reload")
        self.assertEqual(self.scan.counts["comment-todo"], 1)
        self.assertEqual(self.scan.counts["comment-retail"], 1)
        self.assertEqual(self.scan.counts["comment-address"], 1)

    def test_explicit_attributes(self):
        scan = oddscan.FileScan("src/nu2api/thing.cpp", """\
void __cdecl Foo(void);
extern "C" LRESULT __stdcall WindowProc(HWND, UINT, WPARAM, LPARAM);
__declspec(noreturn) void Quit(void);
void Args(i32 *__restrict count);
void Bar(void) {
    __declspec(align(16)) NUVEC position;
}
""")
        self.assertEqual(scan.counts["cdecl"], 1)
        self.assertEqual(scan.counts["stdcall"], 1)
        self.assertEqual(scan.counts["declspec-align"], 1)
        self.assertEqual(scan.counts["declspec-other"], 2)

    def test_compiled_out_prints_are_counted_by_use(self):
        header = oddscan.FileScan("src/decomp.h", """\
static void CompiledOutDebugPrint(const char *format, ...) {
}
#define COMPILED_OUT_DEBUG_PRINT(...) CompiledOutDebugPrint(__VA_ARGS__)
""")
        unit = oddscan.FileScan("src/nu2api/thing.cpp", """\
void Bar(f32 x) {
    COMPILED_OUT_DEBUG_PRINT("x %f", x);
}
""")
        self.assertEqual(header.counts["compiled-out-print"], 0)
        self.assertEqual(unit.counts["compiled-out-print"], 1)

    def test_standard_address_names_are_their_own_class(self):
        scan = oddscan.FileScan("src/legoapi/other.c", "i32 fun_0060a1b0(void);\nextern i32 dat_007facf0;\n"
                                "i32 FUN_0060a1b0(void);\ni32 Thing67e8;\n")
        self.assertEqual(scan.counts["address-name"], 2)
        self.assertEqual(scan.counts["hex-name"], 2)

    def test_map_rows_under_address_names_are_counted(self):
        import pathlib
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            (pathlib.Path(tmp) / "config").mkdir()
            (pathlib.Path(tmp) / "config/symbols.csv").write_text(
                "address,symbol,size,ctype\n0x60a1b0,_fun_0060a1b0,12,\n0x60a1c0,_NuError,1,\n"
                "0x7facf0,dat_007facf0,4,int\n")
            self.assertEqual(oddscan.map_address_names(pathlib.Path(tmp)), 2)

    def test_layout_scaffolding(self):
        self.assertEqual(self.scan.counts["view-type"], 1)
        self.assertEqual(self.scan.counts["assert-offsetof-unit"], 1)
        self.assertGreaterEqual(self.scan.counts["placeholder-field"], 2)

    def test_enums(self):
        self.assertEqual(self.scan.counts["enum-anonymous"], 1)
        self.assertEqual(self.lines("enum-value-name"), [12])
        named = {name: members for name, _, members in self.scan.enums}
        self.assertEqual(named["NAMED_MODE"], [("NAMED_IDLE", 0), ("NAMED_RUN", 5)])
        self.assertEqual(named[None], [("MODE_0x10", 16), ("MODE_OTHER", 17)])

    def test_literal_uses(self):
        uses = {(access, context, value) for access, context, value, _ in self.scan.uses}
        self.assertIn(("object->state", "eq", 3), uses)
        self.assertIn(("object->state", "eq", 7), uses)
        self.assertIn(("object->state", "case", 9), uses)
        self.assertIn(("object->flags", "bitassign", 0x40), uses)
        self.assertIn(("object->flags", "bit", 0x80), uses)
        self.assertIn(("object->flags", "bitassign", 6), uses)
        self.assertIn(("object->count", "bound", 12), uses)
        self.assertIn(("object->state", "assign", "NAMED_RUN"), uses)
        self.assertEqual(self.scan.counts["magic-state"], 3)
        self.assertEqual(self.scan.counts["magic-flag"], 2)
        self.assertEqual(self.scan.counts["magic-mask"], 1)
        self.assertEqual(self.scan.counts["magic-bound"], 1)

    def test_magic_candidates_resolve_owner(self):
        header = oddscan.FileScan("src/game.h", "typedef struct gameobject_s {\n    i32 state;\n    u32 flags;\n"
                                  "    i32 count;\n} GAMEOBJECT;\n")
        magic = oddscan.magic_analysis([header, self.scan], limit=0)
        enum = {e["field"]: e for e in magic["enum_candidates"]}
        self.assertEqual(enum["gameobject_s.state"]["values"], [3, 7, 9])
        self.assertEqual(enum["gameobject_s.state"]["type"], "i32")
        self.assertEqual(enum["gameobject_s.state"]["named_uses"], 1)
        flags = {e["field"]: e for e in magic["flag_candidates"]}
        self.assertEqual(flags["gameobject_s.flags"]["bits"], ["0x40", "0x80"])

    def test_duplicates_across_files(self):
        other = oddscan.FileScan("src/legoapi/other.c", "#define LOCAL_LIMIT 5\ntypedef struct THING_VIEW_PC {\n"
                                 "    i32 other;\n} THING_VIEW_PC;\n")
        scans = [self.scan, other]
        oddscan.cross_file(scans)
        self.assertEqual(other.counts["dup-macro-conflict"], 1)
        self.assertEqual(other.counts["dup-type-conflict"], 1)

    def test_function_pointer_typedefs_are_named(self):
        first = oddscan.FileScan("src/a.c", "typedef void (*FIRST_FN)(i32);\ntypedef void(WINAPI *SECOND_FN)(void *);\n"
                                 "typedef void(third_fn)(i32);\n")
        self.assertEqual([name for name, _ in first.typedefs], ["FIRST_FN", "SECOND_FN", "third_fn"])
        second = oddscan.FileScan("src/b.c", "typedef i32 (*OTHER_FN)(void);\ntypedef void (*FIRST_FN)(i32);\n")
        oddscan.cross_file([first, second])
        self.assertEqual(second.counts["dup-type"], 1)

    def test_check_reports_growth_and_shrink(self):
        result = {"classes": [{"class": "goto", "count": 3}, {"class": "noinline", "count": 1}]}
        over, under = oddscan.check(result, {"goto": 2, "noinline": 4})
        self.assertEqual(over, [("goto", 3, 2)])
        self.assertEqual(under, [("noinline", 1, 4)])
        over, _ = oddscan.check(result, {"goto": 3})
        self.assertEqual(over, [("noinline", 1, None)])

    def test_layout_classes(self):
        body = "".join(f"    x = {n};\n" for n in range(oddscan.DENSE_LINES))
        text = ('extern "C" {\n#include <string.h>\n}\n#include "game.h"\nstatic i32 x;\n#include <stdio.h>\n'
                f"void Dense(void) {{\n{body}}}\n\nvoid Spaced(void) {{\n    x = 1;\n\n{body}}}\n"
                "void Packed(void) {\n    x = 1; x = 2;\n    for (x = 0; x < 2; x++) {\n    }\n"
                "    // x = 3;\n    // keeps x = 3 for the caller\n    /* Foo(x); */\n}\n")
        scan = oddscan.FileScan("src/legoapi/layout.c", text)
        self.assertEqual([line for line, _ in scan.findings["include-mid-file"]], [6])
        self.assertEqual([line for line, _ in scan.findings["dense-function"]], [7])
        self.assertEqual(scan.counts["multi-statement-line"], 1)
        self.assertEqual(scan.counts["commented-code"], 2)
        self.assertEqual(scan.counts["long-function"], 0)

    def test_multi_declaration(self):
        text = (
            "#define PAIR(a, b) int a, b\n"
            "typedef struct FLAGS {\n"
            "    u32 alpha_fail : 2, disable_depth_write : 1,\n"
            "        unknown_03_31 : 29; // flags\n"
            "    int *a, b[4], (*f)(void);\n"
            "    int single;\n"
            "    struct { f32 x; } pos, vel;\n"
            "} FLAGS, *PFLAGS;\n"
            "static const char *names = \"a, b\", *other;\n"
            "int table[] = {1, 2}, count;\n"
            "extern \"C\" i32 e1, e2;\n"
            "int f1(void), f2(int);\n"
            "int Call(int x, int y);\n"
            "class Derived : public Base, public Other {\n"
            "public:\n"
            "    int m1, m2;\n"
            "    Derived() : m1(0), m2(0) {}\n"
            "};\n"
            "PAIR(m3, m4);\n"
            "void Body(void) {\n"
            "    struct __declspec(align(16)) BOX { f32 x; } box1, box2;\n"
            "    for (i = 0, j = 1; i < j; i++, j--) {\n"
            "    }\n"
            "    i = 1, j = 2;\n"
            "    Call(i, j);\n"
            "    p->x = 1, q.y = 2;\n"
            "    return i, j;\n"
            "label:\n"
            "    unsigned u, v;\n"
            "}\n")
        scan = oddscan.FileScan("src/legoapi/decls.cpp", text)
        self.assertEqual([line for line, _ in scan.findings["multi-declaration"]],
                         [3, 5, 7, 2, 9, 10, 11, 12, 16, 21, 29])
        self.assertFalse(oddscan.multi_declaration("for (int i = 0, n = 2"))
        self.assertTrue(oddscan.multi_declaration("NUVEC4 first, last", "block"))
        self.assertFalse(oddscan.multi_declaration("a = 1, b = 2", "block"))
        self.assertFalse(oddscan.multi_declaration("delete a, b", "block"))
        self.assertTrue(oddscan.multi_declaration("u32 a : 2, b : 1", "aggregate"))
        self.assertTrue(oddscan.multi_declaration("void (__cdecl *f)(void), (*g)(void)"))

    def test_int_value_and_bits(self):
        self.assertEqual(oddscan.int_value("-0x10"), -16)
        self.assertEqual(oddscan.int_value("12u"), 12)
        self.assertTrue(oddscan.is_single_bit(0x80000000))
        self.assertFalse(oddscan.is_single_bit(6))
        self.assertEqual(oddscan.eval_constant("1 << 4 | 2", {}), 18)
        self.assertIsNone(oddscan.eval_constant("sizeof(int)", {}))


if __name__ == "__main__":
    unittest.main()
