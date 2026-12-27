#!/usr/bin/env python3
"""Print the object files in retail link order.

The retail linker placed each compiland's code in command-line order, and it
keeps the first copy of a COMDAT (an inline function, a template, a vtable) in
that order too. So the link follows config/units.csv: an object goes where the
compiland that holds most of its mapped code starts (`our_files`). The table has
no row for the vendored Ogg Vorbis files: they go where matching.json places their
first function. A unit that holds only data goes behind the unit that owns the data in front of most of its
own (`data_neighbours`). Any other object keeps its given order after the others.

    python3 tools/linkorder.py build/obj/a.obj build/obj/b.obj ...

The original was linked from the game's own objects and a static library per module (`LIBRARIES`), searched in
that order. `--program` prints the objects that are linked themselves, `--library NAME` the members of one
library, and `--libraries` the library names. The linker takes a member when something first needs it, so inside
a library its order comes from the references in the code, not from this list.

`layout_match` measures the result: how much of the linked executable's code
stands in the original's order. `executable_match` compares the whole file with
the original, byte for byte (tools/match.py reports both).
"""
import argparse
import collections
import csv
import functools
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# A symbol of the linker's map: section:offset, name, address, flags (f: a function), object.
MAP_SYMBOL = re.compile(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:[fi]\s+)*(\S+)\s*", re.I)

# The modules' static libraries: where the original's code of each starts. Everything before the first
# is the game's own objects. The runtime library's code lies in front of the last three.
LIBRARIES = {
    "nucore": 0x4eeda0, "cutscene": 0x4fff00, "gameapi": 0x502000, "socksys": 0x53d800, "nuobject": 0x5435f0, "legoapi": 0x5476e0, "numath": 0x5b2da0,
    "nu3d": 0x5c12e0, "gamelibnet": 0x60dee0, "edtools": 0x617c10, "apiobject": 0x62a5e0, "nufmv": 0x630d60,
    "support": 0x633390, "gamelibutil": 0x633df0, "gamelibobject": 0x642340, "gameliball": 0x64fd90,
    "nusound": 0x693b60, "vorbis": 0x69b220, "editor": 0x6b7c40, "nuwin32": 0x6d3070,
    "stackallocator": 0x740f00, "shader": 0x7412e0,
}
# Units whose code does not show their library. Nothing asks for the rain and the video texture on the first round, so
# their code stands behind all libraries, but their C variables without a start value keep the place of the library.
LIBRARY_OF_UNIT = {"nu2api/exepath": "legoapi", "nu2api/nutrigtable": "nu3d",
                   "nu2api/nurain": "nuobject", "nu2api/nufmv/nufmvtexture": "nufmv"}


@functools.cache
def source_keys(units=ROOT / "config/units.csv", report=ROOT / "matching.json"):
    """The original's address for each unit, by its path without `src/` and suffix; sorts in link order."""
    best = {}
    with open(units, newline="") as handle:
        for row in csv.DictReader(handle):
            start = int(row["start"], 16)
            for entry in row["our_files"].split():
                path, _, size = entry.rpartition(":")
                size = int(size)
                stem = str(Path(path).with_suffix(""))
                if stem not in best or size > best[stem][1] or (size == best[stem][1] and start < best[stem][0]):
                    best[stem] = (start, size)
    keys = {stem: start for stem, (start, _) in best.items()}
    vendored = "lib/ogg-vorbis/"
    report = json.loads(Path(report).read_text())
    for row in report["functions"]:
        for unit in row.get("units") or ():
            if unit.startswith(vendored):
                stem = str(Path("vendored", unit[len(vendored):]).with_suffix(""))
                start = int(row["address"], 16)
                keys[stem] = min(start, keys.get(stem, start))
    for row in report["data"]:
        for unit in row.get("units") or ():
            if unit.startswith(vendored):  # A table without code of its own: any place in the library does.
                keys.setdefault(str(Path("vendored", unit[len(vendored):]).with_suffix("")), LIBRARIES["vorbis"])
    return keys | {stem: keys[before] + 1 for stem, before in data_neighbours(report["data"], keys).items()}


def data_neighbours(data, keys):
    """The unit to link each data-only unit behind: the one that owns the data in front of more than half of
    its symbols in the original. `data` are matching.json rows, `keys` holds the units with code."""
    before = collections.defaultdict(collections.Counter)
    last = None
    for row in sorted((row for row in data if row.get("address") and len(row.get("units") or ()) == 1),
                      key=lambda row: int(row["address"], 16)):
        unit = row["units"][0]
        if unit.startswith("lib/"):
            continue
        stem = str(Path(unit).with_suffix("")).removeprefix("src/")
        if stem in keys:
            last = stem
        elif last:
            before[stem][last] += 1
    votes = {stem: (*counts.most_common(1)[0], counts.total()) for stem, counts in before.items()}
    return {stem: unit for stem, (unit, count, total) in votes.items() if 2 * count > total}


def stem_of(obj):
    parts = Path(obj).with_suffix("").parts
    return "/".join(parts[parts.index("obj") + 1:]) if "obj" in parts else str(Path(obj).with_suffix(""))


def ordered(objects, keys):
    def key(item):
        index, obj = item
        stem = stem_of(obj)
        return (0, keys[stem], index) if stem in keys else (1, 0, index)
    return [obj for _, obj in sorted(enumerate(objects), key=key)]


def library_of(address):
    """The static library whose code covers an address of the original, or None for the game's own objects."""
    return next((name for name, start in reversed(LIBRARIES.items()) if start <= address), None)


def layout_match(functions, linker_map):
    """How many functions of the original are followed by the same function at the same distance in our
    executable, as (kept, total). A function between them that the original does not have, a missing one
    and another order all break the pair, and every function in place means that all of them stand at the
    original's addresses, apart from the start.

    `functions` are matching.json rows, `linker_map` is the text of the /MAP file. Two objects can hold a
    static function of one name, so a name counts only in the objects of the row's units.
    """
    placed = collections.defaultdict(set)
    for line in linker_map.splitlines():
        match = MAP_SYMBOL.fullmatch(line)
        if match:
            owner = match[3].rpartition(":")[2].rpartition(".")[0].lower()
            placed[match[1]].add((int(match[2], 16), owner))
    ours = collections.defaultdict(set)
    for row in functions:
        if not row["target_size"]:
            continue
        address = int(row["address"], 16)
        name = row["symbol"].rpartition(":")[2]
        if name.startswith("$$"):  # A label inside an object, which the map leaves out; the next function shows its place.
            continue
        owners = {Path(unit).stem.rpartition(":")[2].lower() for unit in row.get("units") or ()}
        same = {place for place, owner in placed[name] if owner in owners}
        ours[address] |= same or ({place for place, _ in placed[name]} if len(placed[name]) == 1 else set())
    order = sorted(ours)
    kept = sum(any(place + after - address in ours[after] for place in ours[address])
               for address, after in zip(order, order[1:]))
    return kept, len(order) - 1


def executable_match(original, linked):
    """How many bytes of two executables are the same at the same place in the file, as (same, total). The larger
    file gives the total, so a byte that only one of them has counts as different.

    The time of the build and the checksum, which depends on it, are left out: they change with every link.
    """
    header = struct.unpack_from("<I", linked, 0x3c)[0]
    built = linked[header + 8:header + 12]
    left_out = {header + 0x58, *(place for place in range(0, len(linked) - 3, 4) if linked[place:place + 4] == built)}
    places = {place + index for place in left_out for index in range(4)}
    same = sum(map(int.__eq__, original, linked))
    same -= sum(original[place] == linked[place] for place in places if place < len(original))
    return same, max(len(original), len(linked)) - len(places)


def layout_progress(functions, original, linked=ROOT / "build/LEGOStarWarsSaga.exe"):
    """The `layout_match` and `executable_match` numbers for matching.json, from the linked executable and its map.
    `original` is the content of the original executable."""
    linker_map = linked.with_suffix(".map")
    for path in (linked, linker_map):
        if not path.is_file():
            raise ValueError(f"Missing {path.name}; run make build")
    kept, total = layout_match(functions, linker_map.read_text(errors="replace"))
    numbers = {"layout_functions": total, "layout_matched_functions": kept,
               "layout_match_percent": 100 * kept / total if total else 0.0}
    image = linked.read_bytes()
    if b".rsrc" in image[:0x400]:  # Without Wine there are no resources, and the number would say more about the computer.
        same, size = executable_match(original, image)
        numbers.update(executable_bytes=size, executable_matched_bytes=same, executable_match_percent=100 * same / size)
    return numbers


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    part = parser.add_mutually_exclusive_group()
    part.add_argument("--program", action="store_true", help="Only the objects that are linked themselves")
    part.add_argument("--library", choices=LIBRARIES, help="Only the members of this static library")
    part.add_argument("--libraries", action="store_true", help="Print the library names in link order")
    parser.add_argument("objects", nargs="*")
    args = parser.parse_args(argv)
    if args.libraries:
        print(" ".join(LIBRARIES))
        return
    keys = source_keys()
    objects = ordered(args.objects, keys)
    if args.program or args.library:
        objects = [obj for obj in objects
                   if LIBRARY_OF_UNIT.get(stem_of(obj), library_of(keys.get(stem_of(obj), 0))) == args.library]
    print(" ".join(objects))


if __name__ == "__main__":
    main()
