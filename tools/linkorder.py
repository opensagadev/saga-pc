#!/usr/bin/env python3
"""Print the object files in retail link order.

The retail linker placed each compiland's code in command-line order, and it
keeps the first copy of a COMDAT (an inline function, a template, a vtable) in
that order too. So the link follows config/units.csv: an object goes where the
compiland that holds most of its mapped code starts (`our_files`). The table has
no row for the vendored Ogg Vorbis files: they go where matching.json places their
first function. Objects with no mapped code keep their given order after the others.

    python3 tools/linkorder.py build/obj/a.obj build/obj/b.obj ...

`layout_match` measures the result: how much of the linked executable's code
stands in the original's order (tools/match.py reports it).
"""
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
    for row in json.loads(Path(report).read_text())["functions"]:
        for unit in row.get("units") or ():
            if unit.startswith(vendored):
                stem = str(Path("vendored", unit[len(vendored):]).with_suffix(""))
                start = int(row["address"], 16)
                keys[stem] = min(start, keys.get(stem, start))
    return keys


def ordered(objects, keys):
    def key(item):
        index, obj = item
        parts = Path(obj).with_suffix("").parts
        stem = "/".join(parts[parts.index("obj") + 1:]) if "obj" in parts else str(Path(obj).with_suffix(""))
        return (0, keys[stem], index) if stem in keys else (1, 0, index)
    return [obj for _, obj in sorted(enumerate(objects), key=key)]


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
    objects = sys.argv[1:] if argv is None else argv
    print(" ".join(ordered(objects, source_keys())))


if __name__ == "__main__":
    main()
