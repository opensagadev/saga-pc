#!/usr/bin/env python3
"""The game's resources: icons, version information, manifest and the Games Explorer description.

    python3 tools/resources.py --extract res/orig/LEGOStarWarsSaga.exe build/resources
    python3 tools/resources.py --placeholder build/resources
    python3 tools/resources.py --finish build/LEGOStarWarsSaga.exe src/resources/saga.manifest

The icon, the box picture and the game descriptions are not ours to publish, so `--extract` takes them from
the owner's own executable; src/resources/saga.rc includes the extracted files. Without that executable
`--placeholder` writes blank files of the same sizes, so that the section still has the original's size.

`--finish` does what the original's build did after the link: its resources stand in the order that
Windows' UpdateResource writes (sorted, code page 1252, its own padding), not the linker's; the manifest is among them, and
every named resource and icon stands a second time as language neutral, equal to the American English one.
It also sets the checksum that the original has.
"""
import argparse
import struct
import sys
import zlib
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parent / "decomp-tools"))
from compare import resources  # noqa: E402
from compare.binary import PE, BinaryError  # noqa: E402

LANGUAGES = {0x406: "danish", 0x407: "german", 0x409: "english", 0x40a: "spanish", 0x40c: "french", 0x410: "italian"}
DESCRIPTION_SIZES = {"danish": 3380, "german": 3408, "english": 3404, "spanish": 3404, "french": 3400, "italian": 3400}
THUMBNAIL_SIZE = 74326


def extract(pe, directory):
    found = resources.read(pe)
    directory.mkdir(parents=True, exist_ok=True)
    files = {"thumbnail.png": found["DATA", "__GDF_THUMBNAIL", resources.AMERICAN]}
    for language, name in LANGUAGES.items():
        files[f"gdf_{name}.xml"] = found["DATA", "__GDF_XML", language]
    files["saga.ico"] = resources.icon_file(found, 101)
    for name, data in files.items():
        (directory / name).write_bytes(data)


def placeholder(directory):
    """Blank, valid files of the original's sizes: a clear icon, a black picture, empty game descriptions."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    side = 64
    # A 16-colour bitmap: header, palette, black pixels, and the mask that leaves every pixel clear.
    image = struct.pack("<IiiHHIIiiII", 40, side, 2 * side, 1, 4, 0, 0, 0, 0, 0, 0)
    image += bytes(16 * 4 + side * side // 2) + b"\xff" * (side * side // 8)
    icon = struct.pack("<HHHBBBBHHII", 0, 1, 1, side, side, 16, 0, 1, 4, len(image), 22) + image

    head = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 2, 0, 0, 0))
    tail = chunk(b"IDAT", zlib.compress(bytes((1 + 3 * 256) * 256))) + chunk(b"IEND", b"")
    filler = chunk(b"fiLl", bytes(THUMBNAIL_SIZE - len(head) - len(tail) - 12))
    files = {"saga.ico": icon, "thumbnail.png": head + filler + tail}
    for name, size in DESCRIPTION_SIZES.items():
        text = '<?xml version="1.0" encoding="utf-16"?>\n<GameDefinitionFile />'
        files[f"gdf_{name}.xml"] = b"\xff\xfe" + text.ljust(size // 2 - 1).encode("utf-16-le")
    directory.mkdir(parents=True, exist_ok=True)
    for name, data in files.items():
        (directory / name).write_bytes(data)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--extract", type=Path, nargs=2, metavar=("EXECUTABLE", "DIRECTORY"))
    mode.add_argument("--placeholder", type=Path, metavar="DIRECTORY")
    mode.add_argument("--finish", type=Path, nargs=2, metavar=("EXECUTABLE", "MANIFEST"))
    args = parser.parse_args(argv)
    if args.extract:
        extract(PE(args.extract[0]), args.extract[1])
    elif args.placeholder:
        placeholder(args.placeholder)
    else:
        resources.finish(*args.finish)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, BinaryError) as error:
        sys.exit(f"error: {error!r}")
