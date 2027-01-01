"""Offline object checks cover private data, literals and relocation mappings."""
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from tools import check as check_module, lib
from compare.binary import COFF
from tools.check import check_objects, map_errors
from tools.tests.fixtures import coff_bytes, object_code_labels, object_common, object_data


TEXT = 0x401000
DATA = 0x403000
TARGET = {"image_base": "0x400000", "image_size": "0x10000",
          "text_va": hex(TEXT), "text_size": "0x1000"}


def row(symbol, address=TEXT, size=1):
    return {"symbol": symbol, "address": address, "size": size, "ctype": ""}


def rename(raw, old, new):
    """Rename a short fixture symbol, including to a long compiler literal."""
    raw = bytearray(raw)
    symptr, count = struct.unpack_from("<II", raw, 8)
    for index in range(count):
        offset = symptr + index * 18
        if raw[offset:offset + 8].rstrip(b"\0") == old.encode():
            if len(new) <= 8:
                raw[offset:offset + 8] = new.encode().ljust(8, b"\0")
            else:
                strings = symptr + count * 18
                length = struct.unpack_from("<I", raw, strings)[0]
                raw[offset:offset + 8] = struct.pack("<II", 0, length)
                raw.extend(new.encode() + b"\0")
                struct.pack_into("<I", raw, strings, length + len(new) + 1)
            return raw
    raise AssertionError(f"Fixture symbol not found: {old}")


class ObjectChecksTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def obj(self, raw, name="fixture"):
        path = self.root / (name + ".obj")
        path.write_bytes(raw)
        return COFF(path)

    def check(self, objects, records):
        return check_objects(objects, records, TARGET)

    def test_missing_function_mapping_reports_name_and_unit(self):
        objects = {"src/new.cpp": self.obj(coff_bytes(b"\xc3"))}
        with self.assertRaisesRegex(ValueError, "src/new.cpp: '_f': missing function mapping"):
            self.check(objects, [row("_inventory")])

    def test_unreferenced_private_global_and_literal_both_require_mapping(self):
        literal = "__real@3ff0000000000000"
        objects = {
            "src/private.cpp": self.obj(rename(object_data(bytes(4)), "_data", "$private"), "private"),
            "src/literal.cpp": self.obj(rename(object_data(bytes(8)), "_data", literal), "literal"),
        }
        with self.assertRaises(ValueError) as error:
            self.check(objects, [row("_inventory")])
        message = str(error.exception)
        self.assertIn("'$private': missing data mapping", message)
        self.assertIn(f"'{literal}': missing data mapping", message)
        result = self.check(objects, [row("$private", DATA, 4), row(literal, DATA + 8, 8)])
        self.assertEqual(result["data"], 2)

    def test_section_metadata_and_undefined_declarations_are_not_definitions(self):
        obj = self.obj(object_data(bytes(4)))  # .data section + auxiliary and undefined _ref
        result = self.check({"src/data.cpp": obj}, [row("_data", DATA, 4)])
        self.assertEqual(result["data"], 1)

    def test_compiler_jump_table_label_inside_function_needs_no_data_mapping(self):
        def with_label(size):
            raw = coff_bytes(b"\x90\xc3", total_size=size)
            count = struct.unpack_from("<I", raw, 12)[0]
            insert_at = struct.unpack_from("<I", raw, 8)[0] + count * 18
            raw[insert_at:insert_at] = struct.pack("<8sIhHBB", b"$LN8", 1, 1, 0, 3, 0)
            struct.pack_into("<I", raw, 12, count + 1)
            return self.obj(raw, f"jump_table_{size}")

        result = self.check({"src/video.c": with_label(2)}, [row("_f", size=2)])
        self.assertEqual((result["functions"], result["data"]), (1, 0))
        with self.assertRaisesRegex(ValueError, "'\\$LN8': missing data mapping"):
            self.check({"src/video.c": with_label(1)}, [row("_f", size=1)])

    def test_reused_compiler_jump_label_inside_mapped_code(self):
        raw = coff_bytes(b"\x90\xc3", total_size=2)
        count = struct.unpack_from("<I", raw, 12)[0]
        insert_at = struct.unpack_from("<I", raw, 8)[0] + count * 18
        labels = b"".join(struct.pack("<8sIhHBB", b"$LN8", value, 1, 0, 3, 0)
                          for value in (0, 1))
        raw[insert_at:insert_at] = labels
        struct.pack_into("<I", raw, 12, count + 2)
        obj = self.obj(raw, "reused_jump_label")
        result = self.check({"src/parser.c": obj}, [row("_f", size=2)])
        self.assertEqual((result["functions"], result["data"]), (1, 0))

    def test_unreferenced_common_definition_requires_mapping(self):
        objects = {"src/common.c": self.obj(object_common(), "common")}
        with self.assertRaisesRegex(ValueError, "src/common.c: '_data': missing data mapping"):
            self.check(objects, [])
        unknown = self.check(objects, [row("_data", DATA, None)])
        self.assertEqual((unknown["functions"], unknown["data"]), (0, 1))
        self.assertEqual(unknown["size_differences"], [])
        result = self.check(objects, [row("_data", DATA, 4)])
        self.assertEqual((result["functions"], result["data"]), (0, 1))
        # Value zero is a declaration, even when no map row exists.
        declaration = self.obj(object_common(0), "declaration")
        self.assertEqual(self.check({"src/declaration.c": declaration}, [])["data"], 0)

    def test_common_copies_and_regular_definition_all_count_and_keep_their_sizes(self):
        common = self.obj(object_common(), "common")
        regular = self.obj(object_data(bytes(8)), "regular")
        objects = {"src/a.c": common, "src/b.c": common, "src/c.cpp": regular}
        result = self.check(objects, [row("_data", DATA, 4)])
        self.assertEqual(result["data"], 3)
        self.assertEqual(result["size_differences"], [
            {"unit": "src/c.cpp", "symbol": "_data", "original": 4, "rebuilt": 8}])
        raw = object_data(bytes(4))
        symptr = struct.unpack_from("<I", raw, 8)[0]
        struct.pack_into("<I", raw, symptr + 3 * 18 + 8, 4)
        ambiguous = self.obj(rename(raw, "_ref", "_data"), "ambiguous")
        with self.assertRaisesRegex(ValueError, "ambiguous COFF name.*2 definitions"):
            self.check({"src/ambiguous.c": ambiguous}, [row("_data", DATA, 4)])

    def test_reference_to_common_requires_its_own_mapping(self):
        raw = object_data(bytes(4), relocations=[(0, 3, 6)])
        symptr = struct.unpack_from("<I", raw, 8)[0]
        struct.pack_into("<I", raw, symptr + 3 * 18 + 8, 16)
        objects = {"src/ref.c": self.obj(raw)}
        with self.assertRaises(ValueError) as error:
            self.check(objects, [row("_data", DATA, 4)])
        self.assertIn("missing relocation mapping for '_ref'", str(error.exception))
        self.assertIn("'_ref': missing data mapping", str(error.exception))
        result = self.check(objects, [row("_data", DATA, 4), row("_ref", DATA + 4, 16)])
        self.assertEqual(result["data"], 2)

    def test_unimplemented_inventory_with_unknown_size_is_allowed(self):
        obj = self.obj(coff_bytes(b"\xc3"))
        result = self.check({"src/code.cpp": obj}, [row("_f"), row("_later", TEXT + 8, None)])
        self.assertEqual(result["functions"], 1)

    def test_compiled_definition_with_unknown_original_size_fails(self):
        obj = self.obj(coff_bytes(b"\xc3"))
        with self.assertRaisesRegex(ValueError, "'_f': compiled definition has unknown original size"):
            self.check({"src/code.cpp": obj}, [row("_f", size=None)])

    def test_inlined_inventory_is_allowed_but_not_a_standalone_definition_mapping(self):
        obj = self.obj(coff_bytes(b"\xc3"))
        inline = row("_f", None, None)
        self.assertEqual(self.check({}, [inline])["functions"], 0)
        with self.assertRaisesRegex(ValueError, "standalone definition has only an inlined mapping"):
            self.check({"src/code.cpp": obj}, [inline])
        # Observing an inline occurrence does not rule out a separately recovered copy.
        self.assertEqual(self.check({"src/code.cpp": obj}, [row("_f"), inline])["functions"], 1)

    def test_inlined_reference_requires_a_real_standalone_address(self):
        obj = self.obj(coff_bytes(b"\xe8\0\0\0\0\xc3", relocations=[(1, "_g", 20)]))
        records = [row("_f", size=6), row("_g", None, None)]
        with self.assertRaisesRegex(ValueError, "relocation to inlined-only symbol '_g'"):
            self.check({"src/caller.cpp": obj}, records)
        records.insert(1, row("_g", TEXT + 16, None))
        self.assertEqual(self.check({"src/caller.cpp": obj}, records)["functions"], 1)

    def test_different_rebuilt_sizes_are_allowed_for_work_in_progress(self):
        objects = {"src/code.cpp": self.obj(coff_bytes(b"\x31\xc0\xc3"), "code"),
                   "src/data.cpp": self.obj(object_data(bytes(4)), "data")}
        result = self.check(objects, [row("_f", size=2), row("_data", DATA, 8)])
        self.assertEqual(len(result["size_differences"]), 2)
        self.assertEqual(result["functions"], 1)
        self.assertEqual(result["data"], 1)

    def test_undefined_function_relocation_requires_mapping(self):
        obj = self.obj(coff_bytes(b"\xe8\0\0\0\0\xc3", relocations=[(1, "_g", 20)]))
        with self.assertRaisesRegex(ValueError, "missing relocation mapping for '_g'"):
            self.check({"src/caller.cpp": obj}, [row("_f", size=6)])
        result = self.check({"src/caller.cpp": obj},
                            [row("_f", size=6), row("_g", TEXT + 16, None)])
        self.assertEqual(result["functions"], 1)

    def test_undefined_data_relocation_requires_mapping(self):
        obj = self.obj(object_data(bytes(4), relocations=[(0, 3, 6)]))
        with self.assertRaisesRegex(ValueError, "missing relocation mapping for '_ref'"):
            self.check({"src/data.cpp": obj}, [row("_data", DATA, 4)])
        result = self.check({"src/data.cpp": obj},
                            [row("_data", DATA, 4), row("_ref", DATA + 8, 4)])
        self.assertEqual(result["data"], 1)

    def test_scope_labels_resolve_through_complete_mapped_code_owners(self):
        obj = self.obj(object_code_labels())
        result = self.check({"src/cpu.cpp": obj},
                            [row("_data", DATA, 8), row("_f", TEXT, 12), row("_g", TEXT + 32, 12)])
        self.assertEqual((result["functions"], result["data"]), (2, 1))

    def test_scope_labels_with_unmapped_or_ambiguous_owners_fail(self):
        for kwargs, records in (
                ({}, [row("_data", DATA, 8), row("_f", TEXT, 12)]),
                ({"second_section": 2},
                 [row("_data", DATA, 8), row("_f", TEXT, 12), row("_g", TEXT + 32, 12)])):
            with self.subTest(kwargs=kwargs), self.assertRaisesRegex(ValueError, "one mapped function owner"):
                self.check({"src/cpu.cpp": self.obj(object_code_labels(**kwargs))}, records)

    def test_scope_label_at_complete_function_end_fails(self):
        obj = self.obj(object_code_labels(label_value=14))
        with self.assertRaisesRegex(ValueError, "outside its mapped function"):
            self.check({"src/cpu.cpp": obj},
                       [row("_data", DATA, 8), row("_f", TEXT, 12), row("_g", TEXT + 32, 12)])

    def test_ambiguous_original_mapping_reports_every_candidate_address(self):
        obj = self.obj(coff_bytes(b"\xc3"))
        with self.assertRaises(ValueError) as error:
            self.check({"src/code.cpp": obj}, [row("_f"), row("_f", TEXT + 16)])
        self.assertIn("ambiguous original mapping", str(error.exception))
        self.assertIn("0x00401000, 0x00401010", str(error.exception))

    def test_ambiguous_relocation_mapping_is_not_inferred_from_same_section(self):
        raw = bytearray(coff_bytes(b"\xe8\0\0\0\0\xc3", relocations=[(1, "_g", 20)]))
        symptr = struct.unpack_from("<I", raw, 8)[0]
        struct.pack_into("<IhHBB", raw, symptr + 18 + 8, 0, 1, 0, 6, 0)  # Same-section label
        obj = self.obj(raw)
        with self.assertRaisesRegex(ValueError, "ambiguous relocation mapping for '_g'"):
            self.check({"src/code.cpp": obj},
                       [row("_f", size=6), row("_g", TEXT + 16), row("_g", TEXT + 32)])

    def test_duplicate_coff_names_fail_but_consistent_cross_unit_copies_pass(self):
        obj = self.obj(rename(coff_bytes(b"\x90\xc3", extra_function=True), "_other", "_f"))
        with self.assertRaisesRegex(ValueError, "ambiguous COFF name"):
            self.check({"src/code.cpp": obj}, [row("_f", size=2)])
        obj = self.obj(coff_bytes(b"\xc3"))
        result = self.check({"src/one.cpp": obj, "src/two.cpp": obj}, [row("_f")])
        self.assertEqual(result["functions"], 2)

    def test_inconsistent_code_and_data_definitions_fail(self):
        objects = {"src/code.cpp": self.obj(coff_bytes(b"\xc3"), "code"),
                   "src/data.cpp": self.obj(rename(object_data(bytes(4)), "_data", "_f"), "data")}
        with self.assertRaisesRegex(ValueError, "inconsistent function/data definitions"):
            self.check(objects, [row("_f")])

    def test_functions_must_map_inside_original_text(self):
        obj = self.obj(coff_bytes(b"\xc3"))
        with self.assertRaisesRegex(ValueError, "function address.*outside original .text"):
            self.check({"src/code.cpp": obj}, [row("_f", DATA)])

    def test_external_declaration_unit_must_not_define_code_or_data(self):
        for raw, record in ((coff_bytes(b"\xc3"), row("_f")),
                            (object_data(bytes(4)), row("_data", DATA, 4)),
                            (object_common(), row("_data", DATA, 4))):
            with self.subTest(symbol=record["symbol"]), self.assertRaisesRegex(ValueError, "declarations only"):
                self.check({"src/externals.c": self.obj(raw)}, [record])

    def test_import_address_names_must_not_be_defined_in_other_units(self):
        for name in ("__imp__ApiName@0", "_saga_import_SYSTEM_ordinal_11"):
            obj = self.obj(rename(object_data(bytes(4)), "_data", name))
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "external declarations"):
                self.check({"src/other.c": obj}, [row(name, DATA, 4)])

    def test_mapped_extents_fit_image_and_do_not_cross_text_boundaries(self):
        for address, size in ((0x3fffff, 1), (0x410000, None), (0x40ffff, 2),
                              (TEXT - 1, 2), (TEXT + 0xfff, 2)):
            with self.subTest(address=address, size=size):
                self.assertTrue(map_errors([row("_f", address, size)], TARGET))
        self.assertFalse(map_errors([row("_data", DATA, 16)], TARGET))


class HeaderGuardTests(unittest.TestCase):
    def test_pragma_once_after_the_file_comment_passes(self):
        self.assertEqual(check_module.header_guard_errors("a.h", "/* A. */\n\n#pragma once\n\nint a;\n"), [])
        self.assertEqual(check_module.header_guard_errors("a.h", "#pragma once\n#ifndef MIN\n#define MIN 1\n"
                                                          "#endif\n#ifndef LOCAL\n#define LOCAL\n#endif\n"), [])

    def test_pragma_once_inside_a_condition_is_rejected(self):
        text = "/* Split. */\n\n#ifndef SAGA_SHIM\n#pragma once\n#endif\n"
        self.assertTrue(check_module.header_guard_errors("a.h", text))

    def test_include_guard_is_rejected(self):
        errors = check_module.header_guard_errors("a.h", "#ifndef SAGA_A_H\n#define SAGA_A_H\nint a;\n#endif\n")
        self.assertEqual(len(errors), 2)
        self.assertIn("first directive must be #pragma once", errors[0])
        self.assertIn("a.h:1: include guard SAGA_A_H", errors[1])
        errors = check_module.header_guard_errors("b.h", "#pragma once\n\n#ifndef B_H\n#define B_H\n#endif\n")
        self.assertEqual(errors, ["b.h:3: include guard B_H; use #pragma once"])
        self.assertTrue(check_module.header_guard_errors("c.h", "int c;\n"))

    def test_check_walks_every_header_under_src(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / "src/x").mkdir(parents=True)
            (root / "src/a.h").write_text("#pragma once\n")
            (root / "src/x/b.h").write_text("#pragma once\n")
            check_module.check_header_guards(root)
            (root / "src/x/b.h").write_text("#ifndef SAGA_X_B_H\n#define SAGA_X_B_H\n#endif\n")
            with self.assertRaisesRegex(ValueError, "src/x/b.h:1: include guard SAGA_X_B_H"):
                check_module.check_header_guards(root)

    def test_tree_headers_use_pragma_once(self):
        check_module.check_header_guards()


class HeaderLayoutTests(unittest.TestCase):
    def test_reviewed_debug_headers_are_scoped(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(check_module, "ROOT", Path(temp)):
            src = Path(temp) / "src"
            debug = src / "debug"
            debug.mkdir(parents=True)
            for name in ("diagnostics.h", "skin_trace.h", "support.h"):
                (debug / name).write_text("// reviewed Debug support ABI\n")
            check_module.check_headers()
            for path in (debug / "skin_trace_extra.h", debug / "other.h", src / "skin_trace.h"):
                with self.subTest(path=path):
                    path.write_text("// unrelated headers remain forbidden\n")
                    with self.assertRaisesRegex(ValueError, "Debug skin-trace header"):
                        check_module.check_headers()
                    path.unlink()

    def test_reviewed_native_fmv_header_is_scoped(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(check_module, "ROOT", Path(temp)):
            src = Path(temp) / "src"
            native = src / "nu2api"
            native.mkdir(parents=True)
            (native / "pc_fmv_native.h").write_text("// reviewed native FMV ABI\n")
            check_module.check_headers()
            (native / "unreviewed.h").write_text("// unrelated headers remain forbidden\n")
            with self.assertRaisesRegex(ValueError, "native PC FMV ABI header"):
                check_module.check_headers()

    def test_only_common_and_external_headers_are_allowed(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(check_module, "ROOT", Path(temp)):
            src = Path(temp) / "src"
            src.mkdir()
            check_module.check_headers()
            (src / "externals.h").write_text("// API declarations\n")
            check_module.check_headers()
            (src / "extra").mkdir()
            (src / "extra/other.h").write_text("// forbidden\n")
            with self.assertRaisesRegex(ValueError, "optional src/externals.h"):
                check_module.check_headers()

    def test_fetched_library_headers_are_allowed_where_they_belong(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(check_module, "ROOT", Path(temp)):
            pins = Path(temp) / "tools/decomp-tools/vc8/toolchain.json"
            pins.parent.mkdir(parents=True)
            pins.write_text((lib.ROOT / "tools/decomp-tools/vc8/toolchain.json").read_text())
            src = Path(temp) / "src"
            vendor = src / "lib/libvorbis/lib"
            vendor.mkdir(parents=True)
            (vendor / "os.h").write_text("// original library-local header\n")
            check_module.check_headers()
            for path in (vendor / "unreviewed.h", src / "lib/other/os.h", src / "audio/vorbis/os.h"):
                with self.subTest(path=path):
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_text("// not a file of the library\n")
                    with self.assertRaisesRegex(ValueError, "fetched libraries"):
                        check_module.check_headers()
                    path.unlink()
            self.assertIn("src/lib/libvorbis/lib/codebook.c", check_module.source_files())
            self.assertIn("src/lib/libvorbis/lib/os.h", check_module.source_files(headers=True))


if __name__ == "__main__":
    unittest.main()
