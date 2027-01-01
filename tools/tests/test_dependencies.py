"""The libraries that are compiled with the game: where their files and objects are, and that they are part of the Debug identity."""
from pathlib import Path
import tempfile
import unittest

from tools import debug_identity, lib


class DependencyTests(unittest.TestCase):
    def test_files_units_and_objects(self):
        files = [path.relative_to(lib.ROOT).as_posix() for path in lib.dependency_files()]
        self.assertIn("src/lib/libogg/include/ogg/ogg.h", files)
        self.assertIn("src/lib/libvorbis/lib/lookup.c", files)
        units = [path.relative_to(lib.ROOT).as_posix() for path in lib.dependency_units()]
        self.assertEqual(len(units), 22)
        self.assertNotIn("src/lib/libvorbis/lib/lookup.c", units)  # lsp.c includes it
        self.assertEqual(lib.object_path("src/lib/libogg/src/framing.c"), lib.ROOT / "build/lib__libogg__src__framing.c.obj")

    def test_ignored_sources_are_part_of_the_identity(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "src/lib/libogg/src/framing.c"
            source.parent.mkdir(parents=True)
            (Path(temp) / "Makefile").write_text("# fixture\n")
            source.write_text("int original;\n")
            first = debug_identity.build_identity(temp)
            source.write_text("int changed;\n")
            self.assertNotEqual(first, debug_identity.build_identity(temp))


if __name__ == "__main__":
    unittest.main()
