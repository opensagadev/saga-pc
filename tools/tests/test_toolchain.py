"""The pinned compiler, its headers and the linker, run for real."""

from pathlib import Path
import tempfile
import unittest

from tools.lib import ROOT, load_symbols
from compare.binary import PE
import decomp  # noqa: F401 (tells the shared tools about this game)
from source import standalone
from tools.tests import programs


class CompilerHeadersTests(unittest.TestCase):
    def setUp(self):
        programs.need_compiler(self)

    def compile(self, directory, extension, source, *flags):
        path = Path(directory) / ("probe." + extension)
        path.write_text(source)
        return programs.compiled(path, path.with_suffix(".obj"), *flags)

    def test_original_c_runtime_and_cpp_standard_library_compile(self):
        sources = {
            "c": "#include <stddef.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <math.h>\n"
                 "#include <windows.h>\n"
                 "size_t sdk_probe(FILE *file) { return sizeof(size_t) + ftell(file) + "
                 "GetCurrentProcessId() + (size_t)fabs(-1.0); }\n",
            "cpp": "#include <vector>\n#include <string>\n#include <algorithm>\n"
                   "int sdk_probe() { std::vector<int> values(3, 7); "
                   "std::sort(values.begin(), values.end()); "
                   "return values[0] + std::string(\"sdk\").size(); }\n",
        }
        with tempfile.TemporaryDirectory(prefix="saga-pc-sdk-test-") as temp:
            for extension, source in sources.items():
                with self.subTest(language=extension):
                    self.assertTrue(self.compile(temp, extension, source).defined_symbols())

    def test_mapped_import_types_and_linker_names_match_c_and_cpp_declarations(self):
        # The Bink slots (_saga_import_*) have no declaration: src/externals/bink.h declares the functions.
        imports = [r for r in load_symbols() if r["symbol"].startswith("__imp_")]
        self.assertTrue(imports, "The external declaration inventory must not be empty")
        source = [standalone.all_headers_source()]
        for index, row in enumerate(imports):
            symbol = row["symbol"]
            self.assertEqual(row["size"], 4, symbol)
            name = symbol.removeprefix("__imp__").split("@", 1)[0]
            alias = f"saga_api_type_{index}"
            self.assertIn("(__stdcall *)", row["ctype"], symbol)
            ctype = row["ctype"].replace("(__stdcall *)", f"(__stdcall *{alias})")
            source += [f"typedef {ctype};",
                       f"{alias} saga_probe_{index}(void) {{ return &{name}; }}"]
        with tempfile.TemporaryDirectory(prefix="saga-pc-import-test-") as temp:
            for extension in ("c", "cpp"):
                with self.subTest(language=extension):
                    obj = self.compile(temp, extension, "\n".join(source),
                                       "/WX")
                    undefined = {s["name"] for s in obj.symbols
                                 if s["section"] == 0 and s["storage_class"] == 2}
                    # Native callers use linked thunks for the D3D9/D3DX, DirectInput,
                    # DirectSound and XInput APIs rather than IAT loads: their SDK headers
                    # declare them without dllimport.
                    thunked = ("__imp__D3DX", "__imp__D3DPERF_", "__imp__Direct3DCreate9@",
                               "__imp__DirectInput8Create@", "__imp__DirectSoundCreate8@", "__imp__XInput")
                    expected = {r["symbol"].removeprefix("__imp_") if r["symbol"].startswith(thunked)
                                else r["symbol"] for r in imports}
                    self.assertEqual(undefined, expected)

    def test_source_only_executable_links_crt_stl_sdk_and_runs(self):
        with tempfile.TemporaryDirectory(prefix="saga-pc-link-test-") as temp:
            directory = Path(temp)
            self.compile(temp, "cpp", '#include <vector>\n'
                         'extern "C" int answer(void) { std::vector<int> value(3, 7); '
                         'return value[0]; }')
            cpp_object = directory / "answer.obj"
            (directory / "probe.obj").rename(cpp_object)
            self.compile(temp, "c", '#include <stdio.h>\n#include <windows.h>\n'
                         'extern int answer(void); int main(void) { '
                         'puts("saga-pc source-only executable"); '
                         'return GetCurrentProcessId() ? answer() + 30 : 99; }')
            output = directory / "probe.exe"
            programs.linked(output, directory / "probe.obj", cpp_object)
            self.assertTrue(PE(output).imports())
            self.assertIn("saga-pc source-only executable", programs.run(output, returncode=37, timeout=60).stdout)

    @programs.needs_wine
    def test_debug_link_produces_adjacent_pdb_with_rsds_identity(self):
        with tempfile.TemporaryDirectory(prefix="saga-pc-pdb-test-") as temp:
            self.compile(temp, "c", 'int main(void) { return 0; }')
            output = Path(temp) / "probe.exe"
            programs.linked(output, Path(temp) / "probe.obj", flags=["/DEBUG"])
            self.assertTrue(output.with_suffix(".pdb").read_bytes().startswith(b"Microsoft C/C++ MSF 7.00"))
            references = PE(output)._pdb()
            self.assertEqual([reference["format"] for reference in references], ["RSDS"])
            self.assertTrue(references[0]["path"].lower().endswith("probe.pdb"))


if __name__ == "__main__":
    unittest.main()
