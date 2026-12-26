"""The resource section: written as the original's build wrote it, and read back."""
import struct
import tempfile
import unittest
from pathlib import Path

from tools import resources
from tools.binary import PE
from tools.tests.test_binary import pe_bytes

RVA = 0x1000


def executable(section):
    data = pe_bytes(section + bytes(-len(section) % 0x200))
    optional = 0x98
    struct.pack_into("<II", data, optional + 32, 0x1000, 0x200)
    struct.pack_into("<II", data, optional + 96 + 8 * 2, RVA, len(section))
    data[optional + 224:optional + 232] = b".rsrc\0\0\0"
    struct.pack_into("<I", data, optional + 224 + 36, 0x40000040)
    return data


class ResourceTests(unittest.TestCase):
    found = {(resources.ICON, 1, 0x409): b"icon", ("DATA", "__GDF_XML", 0x406): b"danish!",
             ("DATA", "__GDF_XML", 0x409): b"english", (resources.GROUP_ICON, 101, 0x409): b"group"}

    def load(self, data):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "probe.exe"
            path.write_bytes(data)
            return PE(path)

    def test_a_written_section_reads_back(self):
        self.assertEqual(resources.read(self.load(executable(resources.write(self.found, RVA)))), self.found)

    def test_names_stand_before_numbers_and_the_data_is_padded_with_text(self):
        section = resources.write(self.found, RVA)
        self.assertEqual(struct.unpack_from("<HH", section, 12), (1, 2))
        order = [section.index(data) for data in (b"danish!", b"english", b"icon", b"group")]
        self.assertEqual(order, sorted(order))
        self.assertIn(b"danish!Penglish", section)

    def test_named_resources_and_the_icon_get_a_neutral_copy(self):
        added = resources.with_neutral_copies(self.found).keys() - self.found.keys()
        self.assertEqual(added, {(resources.ICON, 1, 0x400), ("DATA", "__GDF_XML", 0x400),
                                 (resources.GROUP_ICON, 101, 0x400)})

    def test_finish_adds_the_manifest_and_updates_the_headers(self):
        with tempfile.TemporaryDirectory() as temp:
            path, manifest = Path(temp) / "probe.exe", Path(temp) / "probe.manifest"
            path.write_bytes(executable(resources.write(self.found, RVA) + bytes(0x800)))
            manifest.write_bytes(b"<one>\n<two>\n")
            resources.finish(path, manifest)
            pe = PE(path)
            found = resources.read(pe)
            self.assertEqual(found[resources.MANIFEST, 1, 0x409], b"<one>\r\n<two>")
            self.assertEqual(len(found), len(self.found) + 4)
            self.assertEqual(pe.directories[2][1], pe.sections[0]["virtual_size"])
            data = path.read_bytes()
            field = pe.pe_offset + 24 + 64
            self.assertEqual(struct.unpack_from("<I", data, field)[0], resources.checksum(data, field))


    def test_placeholders_have_the_originals_sizes(self):
        with tempfile.TemporaryDirectory() as temp:
            resources.placeholder(Path(temp))
            sizes = {path.name: path.stat().st_size for path in Path(temp).iterdir()}
            self.assertEqual((sizes.pop("saga.ico"), sizes.pop("thumbnail.png")), (2686, 74326))
            self.assertEqual(sizes, {f"gdf_{name}.xml": size for name, size in resources.DESCRIPTION_SIZES.items()})


if __name__ == "__main__":
    unittest.main()
