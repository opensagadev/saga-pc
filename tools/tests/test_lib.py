"""The project's inputs: the original, current objects and the pinned libraries."""

import hashlib
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from tools import lib
from tools.tests.fixtures import write_toolchain
from tools.tests.fixtures import coff_bytes, pe_bytes


class ProjectInputTests(unittest.TestCase):
    def test_retail_hash_and_pinned_image_boundaries_are_verified(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(lib, "ROOT", Path(temp)):
            data = bytearray(pe_bytes(b"\x31\xc0\xc3"))
            struct.pack_into("<I", data, 0x98 + 56, 0x2000)
            path = Path(temp) / "retail.exe"
            path.write_bytes(data)
            target = {"exe": "retail.exe", "sha256": hashlib.sha256(data).hexdigest(),
                      "image_base": "0x400000", "image_size": "0x2000",
                      "text_va": "0x401000", "text_size": "3"}
            self.assertEqual(lib.retail(target).read_va(0x401000, 3), b"\x31\xc0\xc3")
            for field, value in (("sha256", "0" * 64), ("image_size", "0x3000"),
                                 ("image_base", "0x500000"), ("text_size", "4")):
                with self.subTest(field=field), self.assertRaises(ValueError):
                    lib.retail(dict(target, **{field: value}))

    def test_current_sources_require_objects_and_stale_objects_are_ignored(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(lib, "ROOT", Path(temp)):
            root = Path(temp)
            (root / "src").mkdir()
            (root / "src/current.cpp").write_text("// synthetic fixture\n")
            obj = root / "build/obj/current.obj"
            obj.parent.mkdir(parents=True)
            obj.write_bytes(coff_bytes(b"\xc3"))
            (obj.parent / "stale.obj").write_bytes(b"not even a valid object")
            self.assertEqual(set(lib.compiled_objects()), {"src/current.cpp"})
            obj.unlink()
            with self.assertRaisesRegex(ValueError, "Missing build/obj/current.obj"):
                lib.compiled_objects()

    def test_debug_support_is_excluded_without_hiding_native_sources(self):
        with tempfile.TemporaryDirectory() as temp, patch.object(lib, "ROOT", Path(temp)):
            root = Path(temp)
            support = root / "src/debug"
            support.mkdir(parents=True)
            for name in ("log.c", "skin_trace.cpp", "skin_trace_windows.cpp", "crash_diagnostics.cpp",
                         "stream_capture.c", "log_copier.c", "sound_monitor.c"):
                (support / name).write_text("// Debug-only support\n")
                stale = root / "build/obj/debug" / Path(name).with_suffix(".obj")
                stale.parent.mkdir(parents=True, exist_ok=True)
                stale.write_bytes(b"must not read stale diagnostic objects")
            self.assertEqual(lib.compiled_objects(), {})
            for unit in ("src/debug/skin_trace_extra.cpp", "src/debug/crash_diagnostics_extra.cpp",
                         "src/debug/stream_capture_extra.c", "src/debug/log_copier_extra.c",
                         "src/debug/sound_monitor_extra.c", "src/log.c"):
                with self.subTest(unit=unit):
                    native = root / unit
                    native.write_text("// native source\n")
                    expected = lib.object_path(unit).relative_to(root).as_posix()
                    with self.assertRaisesRegex(ValueError, "Missing " + expected):
                        lib.compiled_objects()
                    native.unlink()


class LibraryArchiveTests(unittest.TestCase):
    def test_sdk_archives_resolve_separately_and_missing_ones_require_setup(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            sdk = root / "dxsdk"
            sdk.mkdir()
            (sdk / "DxErr9.lib").write_bytes(b"!<arch>\n")
            vc = root / "build/tools/msvc8/lib"
            vc.mkdir(parents=True)
            (vc / "libcmt.lib").write_bytes(b"!<arch>\n")
            with patch.object(lib, "ROOT", root), patch.object(lib, "DXSDK_LIBRARIES", sdk):
                self.assertEqual(lib.archive_path("dxsdk/DxErr9.lib"), sdk / "DxErr9.lib")
                self.assertEqual(lib.archive_path("libcmt.lib"), vc / "libcmt.lib")
                with self.assertRaisesRegex(ValueError, "make setup"):
                    lib.archive_path("dxsdk/dinput8.lib")

    def test_runtime_update_replaces_package_libraries_and_restamps_extracted_members(self):
        def archive(body):
            return b"!<arch>\n" + b"member.obj/".ljust(16) + b" " * 32 + str(len(body)).ljust(10).encode() \
                + b"`\n" + body + b"\n" * (len(body) & 1)
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            vc = root / "build/tools/msvc8/lib"
            vc.mkdir(parents=True)
            for name in ("libcmt.lib", "libcpmt.lib", "oldnames.lib"):
                (vc / name).write_bytes(archive(b"package " + name.encode()))
            runtime = root / lib.RUNTIME_DIRECTORY
            runtime.mkdir(parents=True)
            (runtime / "libcmt.lib").write_bytes(archive(b"update"))
            (root / "config").mkdir()
            with patch.object(lib, "ROOT", root):
                self.assertIsNone(lib.runtime_libraries(root))
                member = lib.library_member_path("libcmt.lib", 0)
                self.assertEqual(member.read_bytes(), b"package libcmt.lib")
                write_toolchain(root, runtime={"files": {"lib/libcmt.lib": {
                    "sha256": hashlib.sha256((runtime / "libcmt.lib").read_bytes()).hexdigest()}}})
                self.assertEqual(lib.archive_path("libcmt.lib"), runtime / "libcmt.lib")
                self.assertEqual(lib.archive_path("libcpmt.lib"), vc / "libcpmt.lib")
                self.assertEqual(lib.library_member_path("libcmt.lib", 0).read_bytes(), b"update")
                (runtime / "libcmt.lib").write_bytes(archive(b"changed"))
                with self.assertRaisesRegex(ValueError, "changed runtime libraries: libcmt.lib; run make setup"):
                    lib.archive_path("libcmt.lib")


if __name__ == "__main__":
    unittest.main()
