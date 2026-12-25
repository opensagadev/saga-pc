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

The original's shader compiler stands behind the runtime library's code, so it was a static library that
the linker searched last. `--program` prints only the objects before the runtime library's code, `--library`
only the ones behind it.

`layout_match` measures the result: how much of the linked executable's code
stands in the original's order (tools/match.py reports it).
"""
import argparse
import collections
import csv
import functools
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# A symbol of the linker's map: section:offset, name, address, flags (f: a function), object.
MAP_SYMBOL = re.compile(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:[fi]\s+)*(\S+)\s*", re.I)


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


def runtime_start(report=ROOT / "matching.json"):
    """The address of the first function that only the runtime library defines."""
    return min(int(row["address"], 16) for row in json.loads(Path(report).read_text())["functions"]
               if row.get("units") and all(unit.startswith("lib/libc") for unit in row["units"]))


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
        owners = {Path(unit).stem.rpartition(":")[2].lower() for unit in row.get("units") or ()}
        same = {place for place, owner in placed[name] if owner in owners}
        ours[address] |= same or ({place for place, _ in placed[name]} if len(placed[name]) == 1 else set())
    order = sorted(ours)
    kept = sum(any(place + after - address in ours[after] for place in ours[address])
               for address, after in zip(order, order[1:]))
    return kept, len(order) - 1


def layout_progress(functions, linker_map=ROOT / "build/LEGOStarWarsSaga.map"):
    """The `layout_match` numbers for matching.json."""
    if not linker_map.is_file():
        raise ValueError(f"Missing {linker_map.name}; run make build")
    kept, total = layout_match(functions, linker_map.read_text(errors="replace"))
    return {"layout_functions": total, "layout_matched_functions": kept,
            "layout_match_percent": 100 * kept / total if total else 0.0}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    part = parser.add_mutually_exclusive_group()
    part.add_argument("--program", action="store_true", help="Only the objects before the runtime library's code")
    part.add_argument("--library", action="store_true", help="Only the objects behind the runtime library's code")
    parser.add_argument("objects", nargs="+")
    args = parser.parse_args(argv)
    keys = source_keys()
    objects = ordered(args.objects, keys)
    if args.program or args.library:
        start = runtime_start()
        objects = [obj for obj in objects if (keys.get(stem_of(obj), 0) > start) == args.library]
    print(" ".join(objects))


if __name__ == "__main__":
    main()
