"""The pinned compiler, its headers and the linker, run for real."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from tools import cc
from tools.lib import ROOT, load_symbols
from compare.binary import COFF, PE
from tools.decomp import standalone


class CompilerHeadersTests(unittest.TestCase):
    def setUp(self):
        if not (ROOT / "build/tools/msvc8/bin/cl.exe").is_file():
            message = "The pinned compiler is needed for SDK smoke tests; run make setup"
            if os.environ.get("CI"):
                self.fail(message)
            self.skipTest(message)

    def compile(self, directory, extension, source, flags=()):
        path = Path(directory) / ("probe." + extension)
        output = path.with_suffix(".obj")
        path.write_text(source)
        result = subprocess.run([
            sys.executable, str(ROOT / "tools/cc.py"), str(path), str(output),
            "/nologo", "/c", "/Isrc", "/Ibuild/tools/msvc8/include",
            "/Ibuild/tools/msvc8/PlatformSDK/Include", *flags],
            cwd=ROOT, capture_output=True, text=True, timeout=180)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return COFF(output)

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
                                       ("/O2", "/Gy", "/GS-", "/WX"))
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

    def link(self, output, objects, flags=(), env=None):
        return subprocess.run([
            sys.executable, str(ROOT / "tools/cc.py"), "--link", str(output),
            *(str(path) for path in objects), "--", "/nologo", "/machine:x86",
            "/subsystem:console", "/incremental:no", "/manifest:no", *flags],
            cwd=ROOT, env=env, capture_output=True, text=True, timeout=180)

    def test_source_only_executable_links_crt_stl_sdk_and_runs(self):
        with tempfile.TemporaryDirectory(prefix="saga-pc-link-test-") as temp:
            directory = Path(temp)
            self.compile(temp, "cpp", '#include <vector>\n'
                         'extern "C" int answer(void) { std::vector<int> value(3, 7); '
                         'return value[0]; }', ("/MT", "/GS-"))
            cpp_object = directory / "answer.obj"
            (directory / "probe.obj").rename(cpp_object)
            self.compile(temp, "c", '#include <stdio.h>\n#include <windows.h>\n'
                         'extern int answer(void); int main(void) { '
                         'puts("saga-pc source-only executable"); '
                         'return GetCurrentProcessId() ? answer() + 30 : 99; }', ("/MT", "/GS-"))
            output = directory / "probe.exe"
            objects = [directory / "probe.obj", cpp_object]
            # Host-injected linker flags must not be able to change the build.
            env = dict(os.environ, LINK="/ENTRY:invalid_host_entry", _LINK_="/invalid_host_option",
                       LIB="missing-host-libraries", LIBPATH="missing-host-libraries")
            result = self.link(output, objects, env=env)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            pe = PE(output)
            self.assertTrue(pe.imports())
            self.assertEqual(pe.coff_symbol_count, 0)
            _, wibo, run_env = cc.environment()
            result = subprocess.run([wibo, str(output)], env=run_env, capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 37, result.stdout + result.stderr)
            self.assertIn("saga-pc source-only executable", result.stdout)
            result = self.link(output, objects, ("/not-a-real-linker-option",))
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("LNK4044", result.stdout + result.stderr)
            self.assertFalse(output.exists(), "Ignored options must remove the produced executable")

    @unittest.skipUnless(shutil.which("wine"), "wibo cannot write a PDB")
    def test_z7_debug_link_produces_adjacent_pdb_with_rsds_identity(self):
        with tempfile.TemporaryDirectory(prefix="saga-pc-pdb-test-") as temp:
            directory = Path(temp)
            self.compile(temp, "c", 'int main(void) { return 0; }', ("/MT", "/GS-", "/Z7"))
            output = directory / "probe.exe"
            pdb = output.with_suffix(".pdb")
            # A unique process-local endpoint exercises cold PDB server startup.
            # Never stop or reconfigure an existing shared Wine/PDB server.
            env = dict(os.environ, _MSPDBSRV_ENDPOINT_="saga-pc-pdb-test-" + directory.name)
            result = self.link(output, [directory / "probe.obj"],
                               ("/DEBUG", "/OPT:NOREF", "/OPT:NOICF", "/PDB:" + str(pdb)), env=env)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertTrue(pdb.is_file())
            self.assertTrue(pdb.read_bytes().startswith(b"Microsoft C/C++ MSF 7.00"))
            references = PE(output)._pdb()
            self.assertEqual(len(references), 1)
            self.assertEqual(references[0]["format"], "RSDS")
            self.assertTrue(references[0]["path"].lower().endswith("probe.pdb"))

    def test_unresolved_link_and_force_option_fail_without_leaving_an_executable(self):
        with tempfile.TemporaryDirectory(prefix="saga-pc-link-failure-") as temp:
            directory = Path(temp)
            self.compile(temp, "c", 'extern int missing_function(void); '
                         'int main(void) { return missing_function(); }', ("/MT", "/GS-"))
            output = directory / "probe.exe"
            objects = [directory / "probe.obj"]
            original = objects[0].read_bytes()
            alias = directory / "alias.obj"
            os.link(objects[0], alias)
            for destination in (objects[0], alias):
                result = self.link(destination, objects)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Output aliases an input", result.stdout + result.stderr)
                self.assertEqual(destination.read_bytes(), original)
            output.write_bytes(b"previous output must not survive")
            result = self.link(output, objects)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("unresolved external symbol", result.stdout + result.stderr)
            self.assertFalse(output.exists())
            result = self.link(output, objects, ("/FORCE:UNRESOLVED",))
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("Forced linking is unsupported", result.stdout + result.stderr)
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
