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

if __package__:
    from .binary import PE, BinaryError
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from tools.binary import PE, BinaryError

ICON, GROUP_ICON, MANIFEST = 3, 14, 24
NEUTRAL, AMERICAN = 0x400, 0x409
CODE_PAGE = 1252
PADDING = b"PADDINGXXPADDING"
LANGUAGES = {0x406: "danish", 0x407: "german", 0x409: "english", 0x40a: "spanish", 0x40c: "french", 0x410: "italian"}
DESCRIPTION_SIZES = {"danish": 3380, "german": 3408, "english": 3404, "spanish": 3404, "french": 3400, "italian": 3400}
THUMBNAIL_SIZE = 74326


def read(pe):
    """{(type, name, language): bytes} of an executable; a type or name is a number or a string."""
    root, size = pe.directories[2]
    if not size:
        return {}
    base, found = pe.image_base + root, {}

    def walk(offset, path):
        named, numbered = struct.unpack("<HH", pe.read_va(base + offset + 12, 4))
        for index in range(named + numbered):
            key, target = struct.unpack("<II", pe.read_va(base + offset + 16 + 8 * index, 8))
            if key >> 31:
                text = base + (key & 0x7fffffff)
                key = pe.read_va(text + 2, 2 * struct.unpack("<H", pe.read_va(text, 2))[0]).decode("utf-16-le")
            if target >> 31:
                walk(target & 0x7fffffff, (*path, key))
            else:
                rva, length = struct.unpack("<II", pe.read_va(base + target, 8))
                found[(*path, key)] = pe.read_va(pe.image_base + rva, length)

    walk(0, ())
    return found


def _order(key):
    return isinstance(key, int), key


def write(resources, rva):
    """The bytes of a resource section at `rva`: tables level by level, data entries, names, then the data."""
    levels = [[()], [], []]
    for depth in (1, 2):
        levels[depth] = sorted({key[:depth] for key in resources}, key=lambda key: [_order(part) for part in key])
    leaves = sorted(resources, key=lambda key: [_order(part) for part in key])
    children = {}
    for parents, nodes in zip(levels, (levels[1], levels[2], leaves)):
        for parent in parents:
            children[parent] = [node for node in nodes if node[:-1] == parent]
    offset, place = 0, {}
    for node in (node for level in levels for node in level):
        place[node] = offset
        offset += 16 + 8 * len(children[node])
    for leaf in leaves:
        place[leaf] = offset
        offset += 16
    names, text = {}, b""
    for name in dict.fromkeys(part for depth in range(2) for leaf in leaves for part in leaf[depth:depth + 1]
                              if isinstance(part, str)):
        names[name] = offset + len(text)
        text += struct.pack("<H", len(name)) + name.encode("utf-16-le")
    offset += len(text)
    out = bytearray()
    for node in (node for level in levels for node in level):
        below = children[node]
        named = sum(isinstance(child[-1], str) for child in below)
        out += struct.pack("<IIHHHH", 0, 0, 4, 0, named, len(below) - named)
        for child in below:
            key = child[-1]
            out += struct.pack("<II", key if isinstance(key, int) else 0x80000000 | names[key],
                               place[child] if len(child) == 3 else 0x80000000 | place[child])
    data = bytearray()
    start = offset + -offset % 4
    for leaf in leaves:
        data += PADDING[:-len(data) % 4]
        out += struct.pack("<IIII", rva + start + len(data), len(resources[leaf]), CODE_PAGE, 0)
        data += resources[leaf]
    return bytes(out + text + bytes(start - offset) + data)


def with_neutral_copies(resources):
    """Add the language-neutral copy of every named resource and of the icon."""
    result = dict(resources)
    for (kind, name, language), data in resources.items():
        if (isinstance(kind, str) or kind == GROUP_ICON) and language == AMERICAN:
            result[kind, name, NEUTRAL] = data
    first = min((key for key in resources if key[0] == ICON), default=None)
    if first:
        result[(*first[:2], NEUTRAL)] = resources[first]
    return result


def checksum(data, field):
    """The PE checksum of an image whose checksum field stands at offset `field`."""
    padded = bytes(data[:field]) + bytes(4) + bytes(data[field + 4:]) + bytes(len(data) % 2)
    total = sum(struct.unpack(f"<{len(padded) // 2}H", padded))
    while total >> 16:
        total = (total & 0xffff) + (total >> 16)
    return total + len(data)


def finish(path, manifest):
    pe = PE(path)
    header = pe.pe_offset + 24 + len(pe.optional)
    index = next((i for i, section in enumerate(pe.sections) if section["name"] == ".rsrc"), None)
    data = bytearray(pe.data)
    if index is not None:
        if index != len(pe.sections) - 1:
            raise ValueError("The resource section must be the last one")
        resources = with_neutral_copies(read(pe))
        resources[MANIFEST, 1, AMERICAN] = manifest.read_bytes().rstrip(b"\n").replace(b"\n", b"\r\n")
        alignment, file_alignment = struct.unpack_from("<II", pe.optional, 32)
        entry = header + 40 * index
        rva, raw_size, raw_offset = struct.unpack_from("<III", data, entry + 12)
        body = write(resources, rva)
        fill = -len(body) % file_alignment
        stored = body + (PADDING * (fill // len(PADDING) + 1))[:fill]
        data[raw_offset:raw_offset + raw_size] = stored
        struct.pack_into("<I", data, entry + 8, len(body))
        struct.pack_into("<I", data, entry + 16, len(stored))
        optional = pe.pe_offset + 24
        struct.pack_into("<I", data, optional + 8, len(stored) + sum(
            section["raw_size"] for section in pe.sections[:-1] if section["characteristics"] & 0x40))
        struct.pack_into("<I", data, optional + 56, rva + len(body) + -(rva + len(body)) % alignment)
        struct.pack_into("<I", data, optional + 96 + 8 * 2 + 4, len(body))
    field = pe.pe_offset + 24 + 64
    struct.pack_into("<I", data, field, checksum(data, field))
    path.write_bytes(data)


def extract(pe, directory):
    resources = read(pe)
    directory.mkdir(parents=True, exist_ok=True)
    files = {"thumbnail.png": resources["DATA", "__GDF_THUMBNAIL", AMERICAN]}
    for language, name in LANGUAGES.items():
        files[f"gdf_{name}.xml"] = resources["DATA", "__GDF_XML", language]
    # An .ico file holds the group's entries with a file offset in place of the icon's number.
    group = resources[GROUP_ICON, 101, AMERICAN]
    count, = struct.unpack_from("<H", group, 4)
    head, images = bytearray(group[:6]), b""
    for index in range(count):
        entry = group[6 + 14 * index:20 + 14 * index]
        image = resources[ICON, struct.unpack_from("<H", entry, 12)[0], AMERICAN]
        head += entry[:12] + struct.pack("<I", 6 + 16 * count + len(images))
        images += image
    files["saga.ico"] = bytes(head) + images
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
        finish(*args.finish)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, BinaryError) as error:
        sys.exit(f"error: {error!r}")
