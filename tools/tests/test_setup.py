"""Verify downloaded tools and restored caches before they can be used."""

import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import urllib.error
import zipfile

from tools import setup
from tools.lib import ROOT, load_symbols, tree_digest
from tools.binary import COFF, PE
from tools.scan.standalone import all_headers_source


def digest(data):
    return hashlib.sha256(data).hexdigest()


class SetupTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="saga-pc-setup-test-")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        (self.root / "config").mkdir()
        root_patch = patch.object(setup, "ROOT", self.root)
        root_patch.start()
        self.addCleanup(root_patch.stop)
        output_patch = patch("tools.setup.print", create=True)
        output_patch.start()
        self.addCleanup(output_patch.stop)
        self.compiler_files = {"cl.exe": b"synthetic compiler", "1033/clui.dll": b"synthetic DLL"}
        self.tree_files = {"include/stddef.h": b"synthetic CRT header",
                           "lib/msvcrt.lib": b"synthetic CRT library",
                           "PlatformSDK/Include/Windows.h": b"synthetic SDK header",
                           "PlatformSDK/Lib/kernel32.lib": b"synthetic SDK library"}
        self.trees = ("include", "lib", "PlatformSDK/Include", "PlatformSDK/Lib")
        self.archive = self.root / "compiler.zip"
        with zipfile.ZipFile(self.archive, "w") as package:
            for name, data in self.compiler_files.items():
                package.writestr("package/bin/" + name, data)
            package.writestr("package/bin/not-allowed.dll", b"not installed")
            package.writestr("../escape", b"not extracted")
            for name, data in self.tree_files.items():
                package.writestr("package/" + name, data)
        self.pin = {
            "name": "Synthetic test compiler",
            "version": "1",
            "url": "https://invalid.example/compiler.zip",
            "archive_sha256": digest(self.archive.read_bytes()),
            "prefix": "package/bin/",
            "files": {name: digest(data) for name, data in self.compiler_files.items()},
            "trees": {tree: digest(b"".join(
                name[len(tree) + 1:].encode() + b"\0" + digest(data).encode() + b"\n"
                for name, data in sorted(self.tree_files.items()) if name.startswith(tree + "/")))
                for tree in self.trees},
        }
        self.write_pin()
        self.compiler = self.root / "build/tools/msvc8/bin/cl.exe"
        self.objdiff = self.root / "build/tools/bin/objdiff-cli"
        self.objdiff_data = b"synthetic executable"
        (self.root / "config/tools.json").write_text(json.dumps({"objdiff": {
            "version": "1",
            "url": "https://invalid.example/objdiff-cli",
            "sha256": digest(self.objdiff_data),
        }}))

    def write_pin(self):
        (self.root / "config/toolchain.json").write_text(json.dumps(self.pin))

    def test_only_pinned_compiler_files_are_extracted_and_cache_needs_no_network(self):
        setup.install_compiler(self.archive)
        installed = self.root / "build/tools/msvc8/bin"
        self.assertEqual({path.relative_to(installed).as_posix()
                          for path in installed.rglob("*") if path.is_file()},
                         set(self.compiler_files))
        for name, data in self.compiler_files.items():
            self.assertEqual((installed / name).read_bytes(), data)
        for name, data in self.tree_files.items():
            self.assertEqual((installed.parent / name).read_bytes(), data)
        self.assertFalse((self.root / "escape").exists())
        with patch.object(setup, "download") as download:
            setup.install_compiler(None)
        download.assert_not_called()

    def test_corrupt_compiler_cache_is_downloaded_and_repaired(self):
        setup.install_compiler(self.archive)
        self.compiler.write_bytes(b"corrupt cache")
        with patch.object(setup, "download",
                          side_effect=lambda url, dest: shutil.copyfile(self.archive, dest)) as download:
            setup.install_compiler(None)
        download.assert_called_once()
        self.assertEqual(self.compiler.read_bytes(), self.compiler_files["cl.exe"])

    def test_bad_archive_checksum_does_not_install(self):
        self.archive.write_bytes(b"corrupt download")
        with self.assertRaisesRegex(ValueError, "archive SHA-256 mismatch"):
            setup.install_compiler(self.archive)
        self.assertFalse((self.root / "build/tools").exists())

    def test_bad_member_checksum_prevents_partial_installation(self):
        self.pin["files"]["1033/clui.dll"] = "0" * 64
        self.write_pin()
        with self.assertRaisesRegex(ValueError, "file SHA-256 mismatch"):
            setup.install_compiler(self.archive)
        self.assertFalse((self.root / "build/tools").exists())

    def test_changed_missing_and_added_headers_or_libraries_are_repaired(self):
        setup.install_compiler(self.archive)
        root = self.compiler.parent.parent
        (root / "include/stddef.h").write_bytes(b"changed")
        (root / "lib/msvcrt.lib").unlink()
        (root / "PlatformSDK/Include/unpinned.h").write_bytes(b"unexpected")
        setup.install_compiler(self.archive)
        for tree, expected in self.pin["trees"].items():
            self.assertEqual(tree_digest(root / tree), expected)

    def test_tree_checksums_prevent_partial_installation(self):
        self.pin["trees"]["include"] = "0" * 64
        self.write_pin()
        with self.assertRaisesRegex(ValueError, "tree SHA-256 mismatch"):
            setup.install_compiler(self.archive)
        self.assertFalse((self.root / "build/tools").exists())

    def test_archive_path_traversal_inside_allowed_tree_is_rejected(self):
        with zipfile.ZipFile(self.archive, "a") as package:
            package.writestr("package/include/../../escape", b"escape")
        self.pin["archive_sha256"] = digest(self.archive.read_bytes())
        self.write_pin()
        with self.assertRaisesRegex(ValueError, "Unsafe compiler archive member"):
            setup.install_compiler(self.archive)
        self.assertFalse((self.root / "escape").exists())

    def test_tree_symlink_is_not_accepted_as_verified_cache(self):
        setup.install_compiler(self.archive)
        root = self.compiler.parent.parent
        header = root / "include/stddef.h"
        target = self.root / "external-header"
        target.write_bytes(header.read_bytes())
        header.unlink()
        header.symlink_to(target)
        self.assertIsNone(tree_digest(root / "include"))
        setup.install_compiler(self.archive)
        self.assertFalse(header.is_symlink())

    def add_pdb_helpers(self):
        helpers = {name: ("synthetic " + name).encode()
                   for name in ("mspdbsrv.exe", "mspdbcore.dll", "msobj80.dll")}
        self.pin["pdb_helpers"] = {"version": "8.0.50727.42", "files": {
            name: {"url": "https://invalid.example/" + name, "sha256": digest(data)}
            for name, data in helpers.items()}}
        self.write_pin()
        return helpers

    def test_missing_pdb_closure_is_repaired_and_warm_cache_needs_no_network(self):
        setup.install_compiler(self.archive)
        helpers = self.add_pdb_helpers()
        def fetch(url, destination):
            if url == self.pin["url"]:
                shutil.copyfile(self.archive, destination)
            else:
                destination.write_bytes(helpers[url.rsplit("/", 1)[-1]])
        with patch.object(setup, "download", side_effect=fetch) as download:
            setup.install_compiler(None)
        self.assertEqual(download.call_count, 4)
        installed = self.compiler.parent
        for name, data in {**self.compiler_files, **helpers}.items():
            self.assertEqual((installed / name).read_bytes(), data)
        with patch.object(setup, "download") as download:
            setup.install_compiler(None)
        download.assert_not_called()
        (installed / "mspdbcore.dll").write_bytes(b"changed")
        with patch.object(setup, "download", side_effect=fetch):
            setup.install_compiler(self.archive)
        self.assertEqual((installed / "mspdbcore.dll").read_bytes(), helpers["mspdbcore.dll"])

    def test_bad_helper_after_verified_helper_preserves_existing_toolchain(self):
        setup.install_compiler(self.archive)
        before = {p.relative_to(self.compiler.parent.parent): p.read_bytes()
                  for p in self.compiler.parent.parent.rglob("*") if p.is_file()}
        helpers = self.add_pdb_helpers()
        def fetch(url, destination):
            name = url.rsplit("/", 1)[-1]
            destination.write_bytes(helpers[name] if name == "mspdbsrv.exe" else b"corrupt")
        with patch.object(setup, "download", side_effect=fetch):
            with self.assertRaisesRegex(ValueError, "PDB helper SHA-256 mismatch"):
                setup.install_compiler(self.archive)
        after = {p.relative_to(self.compiler.parent.parent): p.read_bytes()
                 for p in self.compiler.parent.parent.rglob("*") if p.is_file()}
        self.assertEqual(after, before)

    def test_helper_cannot_replace_matching_compiler_or_escape_binary_directory(self):
        for name in ("cl.exe", "../escape.dll", "..", "sub/helper.dll", "C:helper.dll", "a\\b.dll"):
            self.pin["pdb_helpers"] = {"files": {name: {"url": "unused", "sha256": "0" * 64}}}
            self.write_pin()
            with self.assertRaisesRegex(ValueError, "separate allowlisted"):
                setup.install_compiler(self.archive)
        self.assertFalse((self.root / "build/tools").exists())

    def test_download_retries_an_overloaded_server_but_not_a_missing_file(self):
        def failure(code):
            return urllib.error.HTTPError("https://example.invalid/tool", code, "refused", None, None)

        with tempfile.TemporaryDirectory() as temp, patch("tools.setup.time.sleep") as sleep, \
                patch("tools.setup.urllib.request.urlopen") as urlopen:
            destination = Path(temp) / "tool"
            urlopen.side_effect = [failure(503), io.BytesIO(b"tool")]
            setup.download("https://example.invalid/tool", destination)
            self.assertEqual(destination.read_bytes(), b"tool")
            self.assertEqual(sleep.call_count, 1)
            for code, attempts in ((404, 1), (503, 4)):
                urlopen.reset_mock()
                urlopen.side_effect = [failure(code)] * 4
                with self.assertRaises(urllib.error.HTTPError):
                    setup.download("https://example.invalid/tool", destination)
                self.assertEqual(urlopen.call_count, attempts)

    def test_bad_objdiff_download_preserves_existing_binary(self):
        self.objdiff.parent.mkdir(parents=True)
        self.objdiff.write_bytes(b"previous binary")
        with patch.object(setup, "download", side_effect=lambda url, dest: dest.write_bytes(b"bad")):
            with self.assertRaisesRegex(ValueError, "objdiff-cli SHA-256 mismatch"):
                setup.install_program("objdiff", "objdiff-cli")
        self.assertEqual(self.objdiff.read_bytes(), b"previous binary")
        self.assertEqual(list(self.objdiff.parent.iterdir()), [self.objdiff])

    def test_verified_objdiff_is_executable_and_warm_cache_needs_no_network(self):
        with patch.object(setup, "download",
                          side_effect=lambda url, dest: dest.write_bytes(self.objdiff_data)):
            setup.install_program("objdiff", "objdiff-cli")
        self.assertEqual(self.objdiff.read_bytes(), self.objdiff_data)
        self.assertEqual(self.objdiff.stat().st_mode & 0o777, 0o755)
        self.objdiff.chmod(0o644)
        with patch.object(setup, "download") as download:
            setup.install_program("objdiff", "objdiff-cli")
        download.assert_not_called()
        self.assertEqual(self.objdiff.stat().st_mode & 0o777, 0o755)

    def write_dxsdk_pin(self, files):
        tools = json.loads((self.root / "config/tools.json").read_text())
        tools["dxsdk"] = {"name": "Synthetic SDK", "files": {
            name: {"url": "https://invalid.example/" + name, "sha256": digest(data)}
            for name, data in files.items()}}
        (self.root / "config/tools.json").write_text(json.dumps(tools))

    def test_dxsdk_libraries_are_verified_and_warm_cache_needs_no_network(self):
        files = {"DxErr9.lib": b"synthetic error library", "dinput8.lib": b"synthetic input library"}
        self.write_dxsdk_pin(files)
        with patch.object(setup, "download",
                          side_effect=lambda url, dest: dest.write_bytes(files[url.rsplit("/", 1)[1]])):
            setup.install_dxsdk()
        dest = self.root / "build/tools/dxsdk/Lib/x86"
        self.assertEqual({p.name: p.read_bytes() for p in dest.iterdir()}, files)
        with patch.object(setup, "download") as download:
            setup.install_dxsdk()
        download.assert_not_called()

    def test_bad_dxsdk_download_installs_nothing(self):
        files = {"DxErr9.lib": b"good", "dinput8.lib": b"expected"}
        self.write_dxsdk_pin(files)
        def fetch(url, dest):
            dest.write_bytes(b"tampered" if url.endswith("dinput8.lib") else files["DxErr9.lib"])
        with patch.object(setup, "download", side_effect=fetch):
            with self.assertRaisesRegex(ValueError, "DirectX SDK library SHA-256 mismatch: dinput8.lib"):
                setup.install_dxsdk()
        self.assertEqual(list((self.root / "build/tools/dxsdk/Lib/x86").iterdir()), [])

    def test_dxsdk_library_names_cannot_escape_the_cache(self):
        self.write_dxsdk_pin({"../escape.lib": b"x"})
        with self.assertRaisesRegex(ValueError, "plain file name"):
            setup.install_dxsdk()

    def git_pinned_package(self):
        """A local repository laid out like the compiler package, pinned by commit."""
        repository = self.root / "upstream"
        for name, data in self.compiler_files.items():
            (repository / "bin" / name).parent.mkdir(parents=True, exist_ok=True)
            (repository / "bin" / name).write_bytes(data)
        for name, data in self.tree_files.items():
            (repository / name).parent.mkdir(parents=True, exist_ok=True)
            (repository / name).write_bytes(data)
        git = ["git", "-C", str(repository), "-c", "user.name=test", "-c", "user.email=test@invalid"]
        subprocess.run(["git", "init", "-q", str(repository)], check=True)
        subprocess.run([*git, "add", "-A"], check=True)
        subprocess.run([*git, "commit", "-q", "-m", "package"], check=True)
        commit = subprocess.run([*git, "rev-parse", "HEAD"], check=True, capture_output=True,
                                text=True).stdout.strip()
        pin = {key: value for key, value in self.pin.items() if key not in ("url", "archive_sha256")}
        return {**pin, "name": "Synthetic secondary compiler", "prefix": "package/bin/",
                "git": {"url": repository.as_uri(), "commit": commit}}

    def test_secondary_compiler_is_fetched_by_commit_into_its_own_directory(self):
        if not shutil.which("git"):
            self.skipTest("git is required")
        self.pin["secondary"] = {"rtm": self.git_pinned_package()}
        self.write_pin()
        setup.install_compiler(None, "rtm")
        installed = self.root / "build/tools/msvc8-rtm"
        for name, data in self.compiler_files.items():
            self.assertEqual((installed / "bin" / name).read_bytes(), data)
        for name, data in self.tree_files.items():
            self.assertEqual((installed / name).read_bytes(), data)
        self.assertFalse((self.root / "build/tools/msvc8").exists())
        with patch.object(setup, "fetch_git_archive") as fetch:
            setup.install_compiler(None, "rtm")
        fetch.assert_not_called()
        (installed / "bin/cl.exe").write_bytes(b"corrupt cache")
        setup.install_compiler(None, "rtm")
        self.assertEqual((installed / "bin/cl.exe").read_bytes(), self.compiler_files["cl.exe"])

    def test_secondary_compiler_checksums_prevent_installation(self):
        if not shutil.which("git"):
            self.skipTest("git is required")
        secondary = self.git_pinned_package()
        secondary["files"] = {**secondary["files"], "cl.exe": "0" * 64}
        self.pin["secondary"] = {"rtm": secondary}
        self.write_pin()
        with self.assertRaisesRegex(ValueError, "file SHA-256 mismatch: cl.exe"):
            setup.install_compiler(None, "rtm")
        self.assertFalse((self.root / "build/tools").exists())

    def test_unknown_or_unsafe_secondary_names_are_rejected(self):
        self.pin["secondary"] = {"../escape": dict(self.pin), "rtm": dict(self.pin)}
        self.write_pin()
        for name in ("sp2", "../escape"):
            with self.assertRaisesRegex(ValueError, "Unknown toolchain"):
                setup.install_compiler(self.archive, name)
        self.assertFalse((self.root / "build/tools").exists())

    def test_setup_installs_every_secondary_compiler(self):
        self.pin["secondary"] = {"rtm": {}, "other": {}}
        self.write_pin()
        with patch("sys.argv", ["setup.py", "--compiler-only"]), \
                patch.object(setup.platform, "system", return_value="Linux"), \
                patch.object(setup.platform, "machine", return_value="x86_64"), \
                patch.object(setup, "install_program"), \
                patch.object(setup, "install_compiler") as install:
            setup.main()
        self.assertEqual([call.args for call in install.call_args_list],
                         [(None,), (None, "rtm"), (None, "other")])

    def test_compiler_only_skips_objdiff_installation(self):
        with patch("sys.argv", ["setup.py", "--compiler-only", "--archive", str(self.archive)]), \
                patch.object(setup.platform, "system", return_value="Linux"), \
                patch.object(setup.platform, "machine", return_value="x86_64"), \
                patch.object(setup, "install_program") as program, \
                patch.object(setup, "install_dxsdk") as dxsdk:
            setup.main()
        program.assert_called_once_with("wibo", "wibo")  # the compilers do not run without it
        dxsdk.assert_not_called()
        self.assertTrue(self.compiler.is_file())

    def runtime_package(self, libraries):
        """A package nested like the runtime update: outer ZIP > patch ZIP > cabinet ZIP > libraries."""
        def pack(members):
            data = io.BytesIO()
            with zipfile.ZipFile(data, "w") as package:
                for name, body in members.items():
                    package.writestr(name, body)
            return data.getvalue()
        cabinet = pack({"FL_" + name: body for name, body in libraries.items()} | {"FL_other": b"not installed"})
        package = self.root / "update.exe"
        package.write_bytes(pack({"update.msp": pack({"CAB_1": cabinet}), "setup.exe": b"never run"}))
        return package

    def write_runtime_pin(self, package, libraries):
        self.pin["runtime"] = {
            "name": "Synthetic runtime update", "version": "1", "url": "https://invalid.example/update.exe",
            "sha256": digest(package.read_bytes()), "layers": ["update.msp", "CAB_1"],
            "files": {name: {"member": "FL_" + name, "sha256": digest(body)} for name, body in libraries.items()}}
        self.write_pin()

    @staticmethod
    def zip_extract(archive, member, directory):
        directory.mkdir(parents=True, exist_ok=True)
        with zipfile.ZipFile(archive) as package:
            (directory / member).write_bytes(package.read(member))
        return directory / member

    def test_runtime_update_installs_only_verified_libraries_and_warm_cache_needs_no_network(self):
        libraries = {"libcmt.lib": b"synthetic C runtime", "libcpmt.lib": b"synthetic C++ runtime"}
        package = self.runtime_package(libraries)
        self.write_runtime_pin(package, libraries)
        with patch.object(setup, "download", side_effect=lambda url, dest: shutil.copyfile(package, dest)), \
                patch.object(setup, "extract_member", side_effect=self.zip_extract):
            setup.install_runtime()
        dest = self.root / "build/tools/msvc8-runtime/lib"
        self.assertEqual({p.name: p.read_bytes() for p in dest.iterdir()}, libraries)
        self.assertEqual([p.name for p in (self.root / "build/tools").iterdir()], ["msvc8-runtime"])
        with patch.object(setup, "download") as download, patch.object(setup, "extract_member") as extract:
            setup.install_runtime()
        download.assert_not_called()
        extract.assert_not_called()
        (dest / "libcmt.lib").write_bytes(b"corrupt cache")
        with patch.object(setup, "extract_member", side_effect=self.zip_extract):
            setup.install_runtime(package)
        self.assertEqual((dest / "libcmt.lib").read_bytes(), libraries["libcmt.lib"])
        self.assertTrue(package.is_file())

    def test_bad_runtime_package_or_library_installs_nothing(self):
        libraries = {"libcmt.lib": b"good", "libcpmt.lib": b"expected"}
        package = self.runtime_package(libraries)
        self.write_runtime_pin(package, libraries)
        tampered = self.runtime_package({**libraries, "libcpmt.lib": b"tampered"})
        with patch.object(setup, "extract_member", side_effect=self.zip_extract) as extract:
            with self.assertRaisesRegex(ValueError, "package SHA-256 mismatch"):
                setup.install_runtime(tampered)
            extract.assert_not_called()
            self.pin["runtime"]["sha256"] = digest(tampered.read_bytes())
            self.write_pin()
            with self.assertRaisesRegex(ValueError, "Runtime library SHA-256 mismatch: libcpmt.lib"):
                setup.install_runtime(tampered)
        self.assertFalse((self.root / "build/tools/msvc8-runtime").exists())

    def test_runtime_names_cannot_escape_the_cache(self):
        libraries = {"libcmt.lib": b"x"}
        package = self.runtime_package(libraries)
        for change in ({"files": {"../libcmt.lib": {"member": "FL_libcmt.lib", "sha256": "0" * 64}}},
                       {"files": {"libcmt.lib": {"member": "dir/FL_libcmt.lib", "sha256": "0" * 64}}},
                       {"layers": ["..", "CAB_1"]}, {"layers": ["*.msp", "CAB_1"]}):
            self.write_runtime_pin(package, libraries)
            self.pin["runtime"].update(change)
            self.write_pin()
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "plain file names"):
                setup.install_runtime(package)

    def test_seven_zip_extracts_only_the_named_member(self):
        if not (shutil.which("7zz") or shutil.which("7z")):
            self.skipTest("7-Zip is required")
        archive = self.root / "package.zip"
        with zipfile.ZipFile(archive, "w") as package:
            package.writestr("wanted", b"member")
            package.writestr("other", b"not extracted")
        path = setup.extract_member(archive, "wanted", self.root / "out")
        self.assertEqual(path.read_bytes(), b"member")
        self.assertEqual([p.name for p in (self.root / "out").iterdir()], ["wanted"])
        with self.assertRaisesRegex(ValueError, "Could not extract missing"):
            setup.extract_member(archive, "missing", self.root / "out2")

    def test_seven_zip_is_required_for_the_runtime_update(self):
        with patch.object(setup.shutil, "which", return_value=None), \
                self.assertRaisesRegex(ValueError, "7-Zip"):
            setup.extract_member(self.root / "package.exe", "member", self.root / "out")

    def test_compiler_only_skips_the_runtime_update(self):
        with patch("sys.argv", ["setup.py", "--compiler-only"]), \
                patch.object(setup.platform, "system", return_value="Linux"), \
                patch.object(setup.platform, "machine", return_value="x86_64"), \
                patch.object(setup, "install_compiler"), \
                patch.object(setup, "install_program"), \
                patch.object(setup, "install_runtime") as runtime:
            setup.main()
        runtime.assert_not_called()



class CompilerHeadersTests(unittest.TestCase):
    def setUp(self):
        if not (ROOT / "build/tools/msvc8/bin/cl.exe").is_file() or not shutil.which("wine"):
            message = "Pinned compiler and Wine are needed for SDK smoke tests; run make setup"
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
        imports = [r for r in load_symbols()
                   if r["symbol"].startswith(("__imp_", "_saga_import_"))]
        self.assertTrue(imports, "The external declaration inventory must not be empty")
        source = [all_headers_source()]
        for index, row in enumerate(imports):
            symbol = row["symbol"]
            self.assertEqual(row["size"], 4, symbol)
            if symbol.startswith("__imp__"):
                name = symbol.removeprefix("__imp__").split("@", 1)[0]
                alias = f"saga_api_type_{index}"
                self.assertIn("(__stdcall *)", row["ctype"], symbol)
                ctype = row["ctype"].replace("(__stdcall *)", f"(__stdcall *{alias})")
                source += [f"typedef {ctype};",
                           f"{alias} saga_probe_{index}(void) {{ return &{name}; }}"]
            else:
                source.append(f"void *saga_probe_{index}(void) {{ return {symbol[1:]}; }}")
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
            run_env = dict(os.environ, WINEPREFIX=str(ROOT / "build/tools/wine"),
                           WINEDEBUG="-all", WINEDLLOVERRIDES="winemenubuilder.exe=d")
            result = subprocess.run([shutil.which("wine"), str(output)], env=run_env,
                                    capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 37, result.stdout + result.stderr)
            self.assertIn("saga-pc source-only executable", result.stdout)
            result = self.link(output, objects, ("/not-a-real-linker-option",))
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("LNK4044", result.stdout + result.stderr)
            self.assertFalse(output.exists(), "Ignored options must remove the produced executable")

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
