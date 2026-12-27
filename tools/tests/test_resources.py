"""The blank resources that stand in for the game's; compare/resources.py in decomp-tools has the tests of the rest."""
import tempfile
import unittest
from pathlib import Path

from tools import resources


class ResourceTests(unittest.TestCase):
    def test_placeholders_have_the_originals_sizes(self):
        with tempfile.TemporaryDirectory() as temp:
            resources.placeholder(Path(temp))
            sizes = {path.name: path.stat().st_size for path in Path(temp).iterdir()}
            self.assertEqual((sizes.pop("saga.ico"), sizes.pop("thumbnail.png")), (2686, 74326))
            self.assertEqual(sizes, {f"gdf_{name}.xml": size for name, size in resources.DESCRIPTION_SIZES.items()})


if __name__ == "__main__":
    unittest.main()
