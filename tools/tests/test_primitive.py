"""Exercise the complete production material linker with original-free CPU state."""
from pathlib import Path
import re
import tempfile
import unittest

from tools.lib import ROOT
import decomp  # noqa: F401 (tells the shared tools about this game)
from source import standalone
from tools.tests import programs


def write_provider(directory):
    production = (ROOT / "src/nu2api/nu3d_includes.cpp").read_text()
    start = production.index("void NuDisplayListLinkMtl(")
    end = production.index("\n}\n", start) + len("\n}\n")
    body = production[start:end]
    if len(re.findall(r"^void ", body, re.MULTILINE)) != 1:
        raise ValueError("Primitive fixture requires exactly the complete material linker")
    # The item helpers and writers the linker calls (static helpers of the same unit).
    helpers_start = production.index("static void Nu3dIncludesItemSetNext(")
    helpers_end = production.index("\n}\n", production.index("static void Nu3dIncludesAddLightState(")) + len("\n}\n")
    body = production[helpers_start:helpers_end] + "\n" + body
    source = directory / "primitive_fixture.c"
    source.write_text(standalone.all_headers_source() + body +
                      (ROOT / "tools/tests/test_primitive_fixture.c").read_text())
    return source


class PrimitiveMaterialTests(unittest.TestCase):
    def test_material_packets_stay_inside_reservations_and_link_in_order(self):
        programs.need_compiler(self)
        (ROOT / "build").mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="primitive-test-", dir=ROOT / "build") as temp:
            directory = Path(temp)
            source = write_provider(directory)
            obj = directory / "primitive_fixture.obj"
            programs.compiled(source, obj)
            executable = directory / "primitive-test.exe"
            programs.linked(executable, obj)
            self.assertEqual(programs.run(executable, cwd=directory, timeout=60).stdout.strip(),
                             "PASS primitive material chain: untextured, new texture, repeated material, reused texture")


if __name__ == "__main__":
    unittest.main()
