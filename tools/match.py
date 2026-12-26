#!/usr/bin/env python3
"""Compare the symbol inventory to retail, using exact bytes and objdiff-cli."""
import argparse
import functools
import json
import math
from pathlib import Path
import re
import subprocess
import sys

if __package__:
    from . import linkorder
    from .decomp import diffclass, idiomscan
    from .matching import fingerprint
    from .binary import COFF, _COFFAnalysis, _PreparedBindings, compare_data, relocate_function, write_function
    from .lib import (ROOT, DefinitionIndex, bindings_for, compiled_objects, dependency_files, covered_bytes,
                      digest, external_symbols, load_code_groups, prepare_code_group_objects, library_objects, load_json, load_symbols, mapping_progress, number, object_path, project, retail, section_mapping_progress, sha256)
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from tools import linkorder
    from tools.decomp import diffclass, idiomscan
    from tools.matching import fingerprint
    from tools.binary import COFF, _COFFAnalysis, _PreparedBindings, compare_data, relocate_function, write_function
    from tools.lib import (ROOT, DefinitionIndex, bindings_for, compiled_objects, dependency_files, covered_bytes,
                     digest, external_symbols, load_code_groups, prepare_code_group_objects, library_objects, load_json, load_symbols, mapping_progress, number, object_path, project, retail, section_mapping_progress, sha256)

OUT = ROOT / "build/objdiff"


def linked_first(definitions, keys):
    """Order a function's (unit, object) pairs so that the copy the linker keeps comes first.

    Several units may emit the same inline function or template. The linker keeps the first copy
    in link order and drops the others, so only that copy is in the executable and is scored."""
    def key(item):
        index, (unit, _) = item
        path = Path(unit)
        stem = str(path.relative_to("src").with_suffix("")) if path.parts[0] == "src" else None
        return (0, keys[stem], index) if stem in keys else (1, 0, index)
    return [definition for _, definition in sorted(enumerate(definitions), key=key)]


def run(command):
    result = subprocess.run([str(arg) for arg in command], capture_output=True,
                            text=True, timeout=120)
    if result.returncode:
        raise RuntimeError(result.stdout + result.stderr)
    return result.stdout


def objdiff():
    pin = load_json(ROOT / "config/tools.json")["objdiff"]
    path = ROOT / "build/tools/bin/objdiff-cli"
    if not path.is_file() or sha256(path) != pin["sha256"]:
        raise ValueError("Missing or changed objdiff-cli; run make setup")
    return path, pin


# Alignment fillers the linker or assembler puts between functions: int3, nop and
# the multi-byte no-op forms of the VC8 runtime's alignment directives.
PADDING_FILLERS = (b"\x8d\xa4\x24\x00\x00\x00\x00", b"\x8d\x9b\x00\x00\x00\x00",
                   b"\x8d\x64\x24\x00", b"\x8d\x49\x00", b"\x8d\x40\x00",
                   b"\x8b\xff", b"\x8b\xc0", b"\x90", b"\xcc")
PADDING_ALIGNMENT = 16


def pads_to(address, gap):
    """True when `gap` filler bytes can align the extent starting at `address`.

    Functions start on 16-byte boundaries; runtime assembler sections and import
    thunks on smaller ones (the start's own alignment, at most 16)."""
    return 0 < gap < min(PADDING_ALIGNMENT, address & -address if address else PADDING_ALIGNMENT)


def is_padding(data):
    """True when `data` is a sequence of whole alignment fillers."""
    offset = 0
    while offset < len(data):
        for filler in PADDING_FILLERS:
            if data.startswith(filler, offset):
                offset += len(filler)
                break
        else:
            return False
    return bool(data)


def padding_runs(functions, target, read, externals=(), data=()):
    """Alignment padding between two mapped extents of the original .text.

    A run qualifies when it is shorter than the alignment, ends on an aligned
    address where the next mapped extent starts, and holds only fillers. It is
    exact when every extent ending where it starts is exact: the compiler and
    linker emit this fill deterministically after it. Extents are functions,
    import thunks and the data stored in .text (the DirectInput tables). Padding after
    import glue is classified but never exact; such a run carries "glue".
    """
    start, total = number(target["text_va"]), number(target["text_size"])
    extents = []
    for row in [*functions, *data]:
        if row.get("target_size") and start <= number(row["address"]) < start + total:
            extents.append((number(row["address"]), row["target_size"], bool(row["exact_match"]), False))
    for row in externals:
        if row["kind"] == "import thunk":
            extents.append((number(row["address"]), row["size"], False, True))
    runs, end, before = [], None, []
    for address, size, exact, glue in sorted(extents):
        gap = address - end if end is not None else 0
        if pads_to(address, gap) \
                and start <= end and address <= start + total and is_padding(read(end, gap)):
            run = {"address": end, "size": gap, "exact": bool(before) and all(e for e, _ in before)}
            if before and all(g for _, g in before):
                run["glue"] = True
            runs.append(run)
        if end is None or address + size > end:
            end, before = address + size, [(exact, glue)]
        elif address + size == end:
            before.append((exact, glue))
    return runs


DATA_PADDING_ALIGNMENT = 4


def data_padding_runs(ranges, sections, image_base, read, alignments=None):
    """Zero fill that the compiler or the linker leaves between two known data extents.

    A run qualifies when it lies in .rdata/.data storage, directly follows a known extent, holds only zero
    bytes, and is shorter than an alignment that explains it: the next known extent starts on a multiple of
    it, and it is four bytes (string literals and other odd-sized items before a four-byte aligned item) or
    at most the alignment of the section that defines that extent (`alignments`, by address).
    """
    alignments = alignments or {}
    merged = []
    for start, size in sorted(ranges):
        if merged and start <= merged[-1][1]:
            merged[-1][1] = max(merged[-1][1], start + size)
        else:
            merged.append([start, start + size])
    storage = []
    for section in sections:
        flags = section["characteristics"]
        if section["name"] in (".rsrc", ".reloc") or flags & 0x20 or not flags & 0x40:
            continue
        start = image_base + section["virtual_address"]
        storage.append((start, start + section["virtual_size"]))
    runs = []
    for (_, end), (start, _) in zip(merged, merged[1:]):
        gap = start - end
        alignment = max(DATA_PADDING_ALIGNMENT, alignments.get(start, 0))
        while alignment > gap and start % alignment:
            alignment //= 2
        if 0 < gap < alignment and alignment >= DATA_PADDING_ALIGNMENT \
                and any(lower <= end and start <= upper for lower, upper in storage) \
                and not any(read(end, gap)):
            runs.append({"address": end, "size": gap})
    return runs


ADDRESS_NAME = re.compile(r"_?fun_[0-9a-f]{8}")


def code_name_progress(records, target):
    """Mapped .text split into identified names and standard address names (fun_XXXXXXXX)."""
    lower = number(target["text_va"])
    upper = lower + number(target["text_size"])

    def clipped(rows):
        return [(max(lower, r["address"]), min(upper, r["address"] + r["size"]) - max(lower, r["address"]))
                for r in rows if r["address"] is not None and r["size"]
                and r["address"] < upper and r["address"] + r["size"] > lower]
    rows = [r for r in records if r["address"] is not None and r["size"]]
    every = covered_bytes(clipped(rows))
    address = covered_bytes(clipped([r for r in rows if ADDRESS_NAME.fullmatch(r["symbol"])]))
    total = upper - lower
    return {"mapping_code_named_bytes": every - address,
            "mapping_code_named_percent": 100 * (every - address) / total,
            "mapping_code_address_named_bytes": address,
            "mapping_code_address_named_percent": 100 * address / total,
            "mapping_code_address_named_functions": sum(bool(ADDRESS_NAME.fullmatch(r["symbol"])) for r in rows
                                                        if lower <= r["address"] < upper)}


# Classes of initialised and zero-fill data storage, strongest first; a byte
# counts in the first class whose ranges hold it.
REPRODUCED_CLASSES = (
    ("exact", "defined by our objects and byte-exact (tools/datadiff.py class =)"),
    ("library", "provided by a pinned archive member whose section is proven byte-exact in place"),
    ("linker", "made by the linker (import tables, exception handler table) and equal in the linked executable"),
    ("different_padding", "defined by our objects; differs only by zero padding (datadiff class p)"),
    ("different", "defined by our objects with real differences (datadiff classes a-f, u)"),
    ("undefined", "identified (mapped) but defined by no object or member"),
    ("padding", "zero gap between known extents (not scored: left out of the total)"),
    ("unidentified", "not mapped"),
)


def reproduced_data(storage, classes):
    """Bytes of each storage kind in each class of REPRODUCED_CLASSES.

    `storage` is {kind: [(start, end)]}; `classes` is {class: [(start, size)]}.
    `reproduced_<kind>_bytes` is exact plus library plus linker: bytes that an object or archive
    member we link, or the linker itself, places exactly.
    """
    def merge(ranges):
        out = []
        for start, end in sorted(ranges):
            if end <= start:
                continue
            if out and start <= out[-1][1]:
                out[-1][1] = max(out[-1][1], end)
            else:
                out.append([start, end])
        return out

    def inside(ranges, lower, upper):
        return sum(max(0, min(upper, b) - max(lower, a)) for a, b in ranges)
    result = {}
    for kind, regions in storage.items():
        total = sum(b - a for a, b in regions)
        seen, counts = [], {}
        for name, _ in REPRODUCED_CLASSES[:-1]:
            ranges = merge([(a, a + n) for a, n in classes.get(name, ())] + [tuple(r) for r in seen])
            counts[name] = sum(inside(ranges, a, b) - inside(seen, a, b) for a, b in regions)
            seen = ranges
        counts["unidentified"] = total - sum(counts.values())
        for name, count in counts.items():
            result[f"reproduced_{kind}_{name}_bytes"] = count
        # Gaps between known symbols are not scored: neither reproduced nor part of the total.
        scored = total - counts["padding"]
        reproduced = counts["exact"] + counts["library"] + counts["linker"]
        result[f"reproduced_{kind}_bytes"] = reproduced
        result[f"reproduced_{kind}_total_bytes"] = scored
        result[f"reproduced_{kind}_gap_bytes"] = counts["padding"]
        result[f"reproduced_{kind}_percent"] = 100 * reproduced / scored if scored else 0.0
    result["reproduced_classes"] = dict(REPRODUCED_CLASSES)
    return result


def data_storage(sections, image_base):
    """{"file_backed_data": [(start, end)], "zero_fill_data": [...]} of the data sections."""
    storage = {"file_backed_data": [], "zero_fill_data": []}
    for section in sections:
        flags = section["characteristics"]
        if section["name"] in (".rsrc", ".reloc") or flags & 0x20 or not flags & 0xc0 or not section["virtual_size"]:
            continue
        start = image_base + section["virtual_address"]
        boundary = start + min(section["raw_size"], section["virtual_size"])
        storage["file_backed_data"].append((start, boundary))
        storage["zero_fill_data"].append((boundary, start + section["virtual_size"]))
    return storage


def reproduced_inputs(records, member_ranges, padding, data_rows, linked=False):
    """Class ranges for reproduced_data from tools/datadiff.py and tools/unmapped.py.

    datadiff compares every current object definition slot by slot (pointers by
    name); where it disagrees with the blob comparison in `data_rows`
    (matching.json "exact"/"different"), datadiff is authoritative. With `linked`,
    the tables that only the linker makes come from the linked executable. Returns
    (classes, disagreements).
    """
    from tools import datadiff
    from tools.unmapped import Context, library_layout, linked_structures, vftable_locators
    scanner = datadiff.Scanner()
    worst = {}
    for row in datadiff.scan(scanner, datadiff.data_rows(scanner)):
        key = (number(row["address"]), row["symbol"])
        cls = row["class"]
        rank = "=" if cls == "=" else "p" if cls == "p" else "x"
        previous = worst.get(key, ("=", 0))[0]
        order = "=px"
        worst[key] = (max(previous, rank, key=order.index), max(row.get("size") or 0, worst.get(key, ("", 0))[1]))
    classes = {"exact": [], "different_padding": [], "different": []}
    for (address, _), (rank, size) in worst.items():
        classes[{"=": "exact", "p": "different_padding", "x": "different"}[rank]].append((address, size))
    ctx = Context(retail(project()["target"]), records, member_ranges)
    classes["library"] = [(address, extent) for (address, _), extent in library_layout(ctx).items()]
    # The compiler places the locator pointer and its table as one item, so it is as exact as the table.
    exact = {address for name in ("exact", "library") for address, _ in classes[name]}
    classes["exact"] += [(a, n) for a, n in vftable_locators(records, scanner.pe.read_va) if a + n in exact]
    classes["linker"] = linked_structures(scanner.pe) if linked else []
    classes["undefined"] = [(r["address"], r["size"]) for r in records if r["address"] is not None and r["size"]] \
        + list(member_ranges)
    classes["padding"] = list(padding)
    by_display = {(number(r["address"]), r["name"]): r["status"] for r in data_rows if r.get("address")}
    disagreements = {"exact_in_report_different_in_datadiff": 0, "different_in_report_exact_in_datadiff": 0}
    for (address, name), (rank, _) in worst.items():
        status = by_display.get((address, name))
        if status == "exact" and rank != "=":
            disagreements["exact_in_report_different_in_datadiff"] += 1
        elif status == "different" and rank == "=":
            disagreements["different_in_report_exact_in_datadiff"] += 1
    return classes, disagreements


def text_coverage(functions, target, externals=(), padding=(), data=()):
    """Describe original text categories without changing exact-match credit.

    `data` rows inside .text (the DirectInput object-format tables the SDK's
    dilib objects place in their code section) are classified as text data:
    neither unclassified nor function credit.
    """
    start, total = number(target["text_va"]), number(target["text_size"])
    end = start + total

    def ranges(rows):
        result = []
        for row in rows:
            size = row.get("target_size", row.get("size"))
            if not size:
                continue
            address = number(row["address"])
            if size < 0 or not start <= address < address + size <= end:
                raise ValueError("Text coverage extent outside original .text")
            result.append((address, size))
        return result

    mapped_ranges = ranges(functions)
    exact_ranges = ranges(row for row in functions if row["exact_match"])
    glue_ranges = ranges(row for row in externals if row["kind"] == "import thunk")
    mapped, exact = covered_bytes(mapped_ranges), covered_bytes(exact_ranges)
    glue = covered_bytes(glue_ranges)
    if covered_bytes(mapped_ranges + glue_ranges) != mapped + glue:
        raise ValueError("Reconstruction and excluded import glue overlap")
    in_text = [row for row in data if row.get("target_size")
               and start <= number(row["address"]) < end]
    data_ranges = ranges(in_text)
    text_data = covered_bytes(data_ranges)
    exact_text_data = covered_bytes(ranges(row for row in in_text if row["exact_match"]))
    if covered_bytes(mapped_ranges + glue_ranges + data_ranges) != mapped + glue + text_data:
        raise ValueError("Text data overlaps functions or import glue")
    reconstruction_total = total - glue
    padding_bytes = sum(run["size"] for run in padding)
    exact_padding = sum(run["size"] for run in padding if run["exact"])
    return {
        "original_text_bytes": total,
        "mapped_reconstruction_bytes": mapped,
        "exact_reconstruction_bytes": exact,
        "mapped_not_exact_bytes": mapped - exact,
        "excluded_import_glue_bytes": glue,
        "text_data_bytes": text_data,
        "exact_text_data_bytes": exact_text_data,
        "unclassified_text_bytes": total - mapped - glue - text_data,
        "strict_original_text_denominator_bytes": total,
        "strict_original_text_exact_percent": 100 * exact / total if total else 0.0,
        "reconstruction_scope_denominator_bytes": reconstruction_total,
        "reconstruction_scope_exact_percent": 100 * exact / reconstruction_total if reconstruction_total else 0.0,
        "mapped_scope_denominator_bytes": mapped,
        "mapped_scope_exact_percent": 100 * exact / mapped if mapped else 0.0,
        "qualification": "Unclassified text includes undiscovered code and unproven padding; "
                         "these percentages compare relocated objects, not the linked image.",
        "alignment_padding_bytes": padding_bytes,
        "exact_alignment_padding_bytes": exact_padding,
        "unclassified_non_padding_text_bytes": total - mapped - glue - text_data - padding_bytes,
        "exact_with_padding_bytes": exact + exact_padding,
        "exact_with_padding_percent": 100 * (exact + exact_padding) / total if total else 0.0,
        "padding_qualification": f"Padding is int3/nop alignment fill shorter than {PADDING_ALIGNMENT} bytes "
                                 "between mapped extents, shorter than the alignment of the extent start it "
                                 "ends on; it is exact "
                                 "only after an exact function.",
    }


def function_counts(functions):
    """Functions counted once per address, split into game code and linked library code.

    A map row is not a function: an alias shares its address with the function it names, and a row
    without a size (an alias such as a `??_E` destructor, or a label inside runtime assembler) has no
    extent of its own. An address counts once, when a row with a size sits on it, and it is exact when one
    of its rows is. Library code is what the units under lib/ provide (the compiler's runtime, the SDK
    objects, Ogg/Vorbis): linked or built from its own source, not decompiled.
    """
    addresses = {}
    for row in functions:
        entry = addresses.setdefault(number(row["address"]), {"sized": False, "exact": False, "library": False,
                                                              "compiled": False})
        entry["sized"] |= bool(row["target_size"])
        entry["exact"] |= bool(row["exact_match"])
        entry["compiled"] |= bool(row.get("units"))
        entry["library"] |= any(unit.startswith("lib/") for unit in row.get("units") or ())
    sized = [entry for entry in addresses.values() if entry["sized"]]
    game = [entry for entry in sized if not entry["library"]]
    library = [entry for entry in sized if entry["library"]]
    return {"functions": len(sized), "exact_functions": sum(entry["exact"] for entry in sized),
            "game_functions": len(game), "exact_game_functions": sum(entry["exact"] for entry in game),
            "differing_game_functions": sum(entry["compiled"] and not entry["exact"] for entry in game),
            "unwritten_game_functions": sum(not entry["compiled"] for entry in game),
            "library_functions": len(library), "exact_library_functions": sum(entry["exact"] for entry in library)}


def progress(functions, target, padding=(), data=(), externals=()):
    """Exact and fuzzy code progress over the original .text.

    fuzzy_coverage_percent = sum(objdiff fuzzy% x size of each original function) / fuzzy_denominator_bytes,
    fuzzy_denominator_bytes = .text - identified alignment padding - identified data stored in .text -
    import thunks. Unported and unidentified code stay in the denominator at 0%, as in objdiff's whole-binary
    fuzzy_match_percent, where padding and data belong to no function symbol. matching_percent and
    matching_with_padding_percent count byte-identical functions (and the alignment padding after them)
    over all of .text. exact_match_percent is the number the README shows: it also credits the exact data
    stored in .text and leaves the import thunks and the padding after them out of the total (the linker
    writes them from the import libraries, no object of ours holds them), so that it reads 100 when
    nothing differs.
    """
    total = number(target["text_size"])
    start = number(target["text_va"])
    for row in functions:
        address = number(row["address"])
        if not start <= address < start + total or address + (row["target_size"] or 0) > start + total:
            raise ValueError(f"Function outside original .text: {row['name']}")
    mapped = covered_bytes((number(r["address"]), r["target_size"])
                           for r in functions if r["target_size"])
    matched = covered_bytes((number(r["address"]), r["target_size"])
                            for r in functions if r["exact_match"])
    # Credit each original byte at most once. With overlapping aliases, use the
    # least similar comparison; an extra definition cannot inflate coverage.
    endpoints = []
    for index, row in enumerate(functions):
        if not row.get("objects") or not row["target_size"]:
            continue
        scores = [obj["objdiff_percent"] for obj in row["objects"]]
        if any(type(score) not in (int, float) or not math.isfinite(score)
               or not 0 <= score <= 100 for score in scores):
            raise ValueError(f"Invalid objdiff score for {row['name']}")
        address = number(row["address"])
        score = scores[0]  # the copy the linker keeps
        endpoints.extend(((address, 1, index, score),
                          (address + row["target_size"], -1, index, score)))
    active = {}
    fuzzy_bytes = 0.0
    previous = None
    for address, action, index, score in sorted(endpoints):
        if previous is not None and active:
            fuzzy_bytes += (address - previous) * min(active.values()) / 100
        if action < 0:
            del active[index]
        else:
            active[index] = score
        previous = address
    matched_padding = sum(run["size"] for run in padding if run["exact"])
    padding_bytes = sum(run["size"] for run in padding)
    in_text = [row for row in data
               if row.get("target_size") and start <= number(row["address"]) < start + total]
    text_data = covered_bytes((number(row["address"]), row["target_size"]) for row in in_text)
    matched_text_data = covered_bytes((number(row["address"]), row["target_size"]) for row in in_text
                                      if row.get("exact_match"))
    thunks = covered_bytes((number(row["address"]), row["size"]) for row in externals
                           if row["kind"] == "import thunk" and row.get("size"))
    glue = thunks + sum(run["size"] for run in padding if run.get("glue"))
    denominator = total - padding_bytes - text_data - thunks
    exact_bytes = matched + matched_padding + matched_text_data
    return {"text_bytes": total, "mapped_code_bytes": mapped,
            "matched_code_bytes": matched, "matching_percent": 100 * matched / total,
            "padding_bytes": padding_bytes,
            "matched_padding_bytes": matched_padding,
            "matched_code_with_padding_bytes": matched + matched_padding,
            "matching_with_padding_percent": 100 * (matched + matched_padding) / total,
            "import_thunk_bytes": glue, "matched_text_data_bytes": matched_text_data,
            "exact_match_bytes": exact_bytes, "exact_match_total_bytes": total - glue,
            "exact_match_percent": 100 * exact_bytes / (total - glue) if total > glue else 0.0,
            "fuzzy_text_data_bytes": text_data,
            "fuzzy_denominator_bytes": denominator,
            "fuzzy_coverage_percent": 100 * fuzzy_bytes / denominator if denominator else 0.0,
            "mapped_functions": len(functions),
            "matched_functions": sum(r["exact_match"] for r in functions),
            **function_counts(functions)}


def stored_comparisons(cache, fresh, partial):
    """The comparison cache to store after a run: `fresh` holds this run's entries (address|target|base keys).

    A full run compared every function, so its entries are the whole cache. A partial run (--function)
    rewrote the comparison objects of its functions: an older entry under the same stem names other base
    bytes and must go, or a later run would reuse it and score those objects without rewriting them.
    """
    if not partial:
        return fresh
    stems = {hit["stem"] for hit in fresh.values()}
    return {**{key: hit for key, hit in cache.items() if hit.get("stem") not in stems}, **fresh}


def objdiff_percent(measures):
    # Protobuf JSON omits scalar fields at their default value, including 0%.
    value = measures.get("fuzzy_match_percent", 0.0)
    if (type(value) not in (int, float) or not 0 <= value <= 100
            or not math.isfinite(value)):
        raise ValueError("objdiff fuzzy_match_percent must be a finite percentage")
    return float(value)


def objdiff_progress(report, functions):
    # Native objdiff weights every comparison object by its original code size.
    # Copies and aliases are repeated here; exact coverage uses the union above.
    compared = sum(row["target_size"] * len(row["objects"])
                   for row in functions if row["objects"])
    if report is None and compared == 0:
        return {"objdiff_fuzzy_percent": 0.0, "objdiff_total_code": 0}
    measures = report.get("measures") if isinstance(report, dict) else None
    if not isinstance(measures, dict):
        raise ValueError("objdiff report must contain measures")
    total = measures.get("total_code", 0)
    # Protobuf uint64 values are serialized as decimal strings by the pinned CLI.
    if isinstance(total, str) and re.fullmatch(r"0|[1-9][0-9]*", total):
        total = int(total)
    if type(total) is not int or total < 0:
        raise ValueError("objdiff total_code must be a nonnegative integer")
    if total != compared:
        raise ValueError(f"objdiff total_code {total} differs from compared original extents {compared}")
    return {"objdiff_fuzzy_percent": objdiff_percent(measures), "objdiff_total_code": total}


def repository_paths(value):
    """Report paths relative to the repository so reports carry no local directories."""
    prefix = str(ROOT) + "/"
    if isinstance(value, dict):
        return {repository_paths(k): repository_paths(v) for k, v in value.items()}
    if isinstance(value, list):
        return [repository_paths(v) for v in value]
    if isinstance(value, str) and value.startswith(prefix):
        return value[len(prefix):]
    return value


def srgb_linear(channel):
    channel /= 255
    return channel / 12.92 if channel <= 0.04045 else ((channel + 0.055) / 1.055) ** 2.4


def contrast(background, text):
    """WCAG contrast ratio between two (r, g, b) colours of 0..255 channels."""
    def luminance(rgb):
        r, g, b = (srgb_linear(channel) for channel in rgb)
        return 0.2126 * r + 0.7152 * g + 0.0722 * b
    lighter, darker = sorted((luminance(background), luminance(text)), reverse=True)
    return (lighter + 0.05) / (darker + 0.05)


def oklch_to_srgb(lightness, chroma, hue):
    """(r, g, b) of 0..255 channels for an OKLCH colour, or None outside the sRGB gamut."""
    a, b = chroma * math.cos(math.radians(hue)), chroma * math.sin(math.radians(hue))
    l = (lightness + 0.3963377774 * a + 0.2158037573 * b) ** 3
    m = (lightness - 0.1055613458 * a - 0.0638541728 * b) ** 3
    s = (lightness - 0.0894841775 * a - 1.2914855480 * b) ** 3
    linear = (4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
              -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
              -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s)
    if min(linear) < -1e-9 or max(linear) > 1 + 1e-9:
        return None
    return tuple(round(255 * (12.92 * c if c <= 0.0031308 else 1.055 * max(c, 0) ** (1 / 2.4) - 0.055))
                 for c in linear)


# The percentage badges are our own SVG files in shields' for-the-badge look (shields
# forces white text on darker colours and has no text colour parameter), with one text
# colour on every badge. Set BADGE_TEXT to (0xff, 0xff, 0xff) for shields' white text.
BADGE_TEXT = (0x1a, 0x1a, 0x1a)
# A perceptual gradient over shields' named colours: (percent, colour) stops, red up to
# 50 %, orange at 80 %, brightgreen at 100 % (97ca00 for shields' plain green), linear in
# the percentage between them and interpolated in OKLCH along the shorter hue arc, so
# orange runs to green through yellow rather than through olive.
BADGE_STOPS = ((50, "e05d44"), (80, "fe7d37"), (100, "44cc11"))


def srgb_to_oklch(rgb):
    """(lightness, chroma, hue in degrees) of an (r, g, b) colour of 0..255 channels."""
    r, g, b = (srgb_linear(channel) for channel in rgb)
    l, m, s = (value ** (1 / 3) for value in (0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b,
                                             0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b,
                                             0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b))
    a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s
    b = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s
    return (0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, math.hypot(a, b),
            math.degrees(math.atan2(b, a)) % 360)


@functools.lru_cache(maxsize=None)
def badge_color(value):
    """Hex colour (RRGGBB, no '#') for a percentage badge, from the value as the badge displays it.

    The colour runs through BADGE_STOPS (flat before the first and after the last), with
    the chroma reduced where the interpolation leaves the sRGB gamut.
    """
    shown = min(max(shown_percent(value), 0), 100)
    if shown <= BADGE_STOPS[0][0]:
        return BADGE_STOPS[0][1]
    for (low, low_color), (high, high_color) in zip(BADGE_STOPS, BADGE_STOPS[1:]):
        if shown <= high:
            t = (shown - low) / (high - low)
            first, second = (srgb_to_oklch(bytes.fromhex(color)) for color in (low_color, high_color))
            hue_step = (second[2] - first[2] + 180) % 360 - 180
            lightness, chroma = (a + (b - a) * t for a, b in zip(first[:2], second[:2]))
            hue = first[2] + hue_step * t
            while (rgb := oklch_to_srgb(lightness, chroma, hue)) is None:
                chroma -= 0.001
            return bytes(rgb).hex()
    return BADGE_STOPS[-1][1]


# Character widths of Verdana 10px from anafanafo 2.0.0 (the table shields' badge-maker
# measures with), for the characters the badges use.
VERDANA_10PX_WIDTHS = {
    "bold": dict(zip(" %.0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ", (
        3.42, 12.72, 3.61, *[7.11] * 10,
        7.76, 7.62, 7.24, 8.3, 6.83, 6.5, 8.11, 8.37, 5.46, 5.55, 7.71, 6.37, 9.48,
        8.47, 8.5, 7.33, 8.5, 7.82, 7.1, 6.82, 8.12, 7.64, 11.28, 7.64, 7.37, 6.92))),
    "normal": dict(zip(" %.0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ", (
        3.52, 10.76, 3.64, *[6.36] * 10,
        6.84, 6.86, 6.98, 7.71, 6.32, 5.75, 7.75, 7.51, 4.21, 4.55, 6.93, 5.57, 8.43,
        7.48, 7.87, 6.03, 7.87, 6.95, 6.84, 6.16, 7.32, 6.84, 9.89, 6.85, 6.15, 6.85))),
}


def shown_percent(value):
    """A percentage as the badges show it: three decimals, and 100.000 only when nothing is missing
    (99.9996 reads 99.999, not 100.000)."""
    return min(float(f"{value:.3f}"), 99.999) if value < 100 else 100.0


def svg_number(value):
    return f"{round(value, 2):g}"


def badge_svg(message, color, label=""):
    """SVG text of a for-the-badge style badge, laid out as shields' badge-maker 6.0.0 does it.

    Widths come from VERDANA_10PX_WIDTHS (truncated to whole pixels, plus 1.25 letter
    spacing per character) and each text carries textLength, so the result does not
    depend on the viewer's fonts. The message is BADGE_TEXT on `color`; a label sits in
    white on shields' grey.
    """
    label, message = label.upper(), message.upper()

    def width(text, weight):
        return int(sum(VERDANA_10PX_WIDTHS[weight][char] for char in text)) + 1.25 * len(text) if text else 0
    # Whole-pixel rectangles (shields keeps the fraction) so the README can give the size.
    label_width = math.ceil(24 + width(label, "normal")) if label else 0
    message_width = math.ceil(24 + width(message, "bold"))
    accessible = f"{label}: {message}" if label else message
    texts = []
    if label:
        texts.append(f'<text transform="scale(.1)" x="{svg_number(10 * label_width / 2)}" y="175" '
                     f'textLength="{svg_number(10 * width(label, "normal"))}">{label}</text>')
    texts.append(f'<text transform="scale(.1)" x="{svg_number(10 * (label_width + message_width / 2))}" y="175" '
                 f'textLength="{svg_number(10 * width(message, "bold"))}" fill="#{bytes(BADGE_TEXT).hex()}" '
                 f'font-weight="bold">{message}</text>')
    rects = ([f'<rect width="{svg_number(label_width)}" height="28" fill="#555"/>'] if label else []) + [
        f'<rect{f" x={chr(34)}{svg_number(label_width)}{chr(34)}" if label else ""} '
        f'width="{svg_number(message_width)}" height="28" fill="#{color}"/>']
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{svg_number(label_width + message_width)}" '
            f'height="28" role="img" aria-label="{accessible}"><title>{accessible}</title>'
            f'<g shape-rendering="crispEdges">{"".join(rects)}</g>'
            '<g fill="#fff" text-anchor="middle" font-family="Verdana,Geneva,DejaVu Sans,sans-serif" '
            f'text-rendering="geometricPrecision" font-size="100">{"".join(texts)}</g></svg>\n')


BADGE_DIR = "docs/badges"


def brief_percent(value):
    """A percentage for a README sentence: two decimals, cut off, so that the text never says more than
    the badge."""
    return f"{math.floor(value * 100 + 1e-9) / 100:.2f}%"


def render_badges(stats, content):
    """The README text with its badge blocks for `stats`, and {repository path: SVG text}.

    The matching block is the headline badges: fuzzy, exact and layout. The mapping block is a folded
    section for interested readers: what these numbers mean, the function count, and what is identified.
    A sentence or a part of one is left out when the report does not carry its numbers.
    """
    svgs = {}

    def image(field, name, label):
        message = f"{shown_percent(stats[field]):.3f}%"
        svg = badge_svg(message, badge_color(stats[field]), label)
        path = f"{BADGE_DIR}/{name}.svg"
        svgs[path] = svg
        width = re.match(r'<svg [^>]*width="([^"]+)"', svg).group(1)
        return f'<img src="{path}" alt="{label}: {message}" width="{width}" height="28">'

    exact = next(field for field in ("exact_match_percent", "matching_with_padding_percent", "matching_percent")
                 if field in stats)
    badge = ("<!-- matching-badge -->\n" + image("fuzzy_coverage_percent", "fuzzy-code-match", "fuzzy match")
             + " " + image(exact, "exact", "exact match")
             + (" " + image("layout_match_percent", "layout", "layout match") if "layout_match_percent" in stats else "")
             + "<!-- /matching-badge -->")

    libraries = " (linked libraries included)" if stats.get("library_functions") else ""
    badges = [
        "*Fuzzy match*: the share of all code, by size, that lines up with the original. A function that "
        "differs counts for the part that matches.",
        f"*Exact match*: the share of all code, by size, in byte-identical functions{libraries}. One differing "
        "instruction makes a whole function not exact."]
    if "layout_match_percent" in stats:
        badges.append("*Layout match*: the share of all functions, by count, that are followed by the same function, "
                      "at the same distance, as in the original. At 100% all code stands where the original has it.")
    sections = [("The badges", badges)]
    # The exact number is byte weighted and all or nothing per function: one differing instruction in a
    # 6 KB function costs all 6 KB. The count, of the functions we wrote only, is the finer view.
    if stats.get("game_functions"):
        share = brief_percent(100 * stats["exact_game_functions"] / stats["game_functions"])
        lines = [f"**{stats['exact_game_functions']:,} of {stats['game_functions']:,}** game functions are "
                 f"byte-identical ({share})"]
        lines += [f"{stats[field]:,} {words}" for field, words in (
            ("differing_game_functions", "still differ"), ("unwritten_game_functions", "are not written yet"))
            if stats.get(field)]
        if stats.get("library_functions"):
            lines.append(f"{stats['library_functions']:,} library functions are not counted")
        sections.append(("Functions", lines))
    # The mapped numbers count proven alignment padding between known extents when the report has it;
    # mapping_<kind>_percent stays the symbol-only number.
    def mapped(kind):
        return stats.get(f"mapping_{kind}_with_padding_percent", stats[f"mapping_{kind}_percent"])
    code = f"Code: **{brief_percent(mapped('code'))}**"
    if "mapping_code_named_percent" in stats:
        # Named is a share of the mapped function bytes alone, padding left out, so that it and the
        # address-named rest add up to 100 %.
        named, address_named = stats["mapping_code_named_percent"], stats["mapping_code_address_named_percent"]
        share = 100 * named / (named + address_named) if named + address_named else 0
        count = stats.get("mapping_code_address_named_functions")
        code += (f" ({brief_percent(share)} by size under real names"
                 + (f", {count:,} small functions still `fun_XXXXXXXX`" if count else "") + ")")
    data = f"Data in the file: **{brief_percent(mapped('file_backed_data'))}**"
    if "reproduced_file_backed_data_percent" in stats:
        data += f" ({brief_percent(stats['reproduced_file_backed_data_percent'])} byte for byte)"
    sections.append(("Identified in the executable", [
        code, data, f"Zero-filled storage: **{brief_percent(stats['mapping_zero_fill_data_percent'])}**"]))
    table = ("<!-- mapping-badge -->\n<details>\n<summary>What the numbers mean, and more detail</summary>\n\n"
             + "".join(f"**{title}**\n\n" + "".join(f"- {line}\n" for line in lines) + "\n"
                       for title, lines in sections)
             + "How each number is counted, and every byte not yet covered: "
             "[docs/mapping/status.md](docs/mapping/status.md).\n\n</details>\n<!-- /mapping-badge -->")
    for metric, replacement in (("matching", badge), ("mapping", table)):
        content, count = re.subn(f"<!-- {metric}-badge -->.*?<!-- /{metric}-badge -->",
                                lambda _: replacement, content, flags=re.S)
        if count != 1:
            raise ValueError(f"README must have one {metric}-badge marker pair")
    return content, svgs


def update_badge(stats):
    """Rewrite the README badge blocks and the badge SVGs from matching.json progress."""
    path = ROOT / "README.md"
    content, svgs = render_badges(stats, path.read_text())
    path.write_text(content)
    for name, svg in svgs.items():
        (ROOT / name).parent.mkdir(parents=True, exist_ok=True)
        (ROOT / name).write_text(svg)


def display_name(symbol):
    return symbol[1:] if symbol.startswith("_") and not symbol.startswith("__") else symbol


def print_diff(diff, symbol_name):
    for side, label in (("left", "RETAIL"), ("right", "REBUILT")):
        print(label)
        for symbol in diff[side]["symbols"]:
            if symbol["name"] == symbol_name:
                for line in symbol.get("instructions", []):
                    # Insertions/deletions leave an alignment gap on the other side.
                    ins = line.get("instruction")
                    if ins is not None:
                        print(f"  {int(ins['address']):08x}  {ins.get('formatted', '')}")


def input_hashes(config):
    """Hashes of every file a report depends on (summary.json "inputs")."""
    inputs = [ROOT / "Makefile", *sorted((ROOT / "src").rglob("*.h")),
              *sorted(p for p in (ROOT / "config").glob("*") if p != fingerprint.OPEN),  # agents' notes
              *sorted((ROOT / "tools").rglob("*.py")), *sorted((ROOT / "tools").rglob("*.def")),
              *sorted((ROOT / "src").rglob("*.cpp")),
              *sorted((ROOT / "src").rglob("*.c"))]
    inputs.extend(dependency_files(ROOT))
    if config.get("code_groups") and ROOT / config["code_groups"] not in inputs:
        inputs.append(ROOT / config["code_groups"])
    return {p.relative_to(ROOT).as_posix(): sha256(p) for p in inputs}


def object_hashes(objects):
    return {object_path(unit).relative_to(ROOT).as_posix(): digest(obj.data)
            for unit, obj in sorted(objects.items())}


def committed(report):
    """matching.json: the report without what changes on every rebuild and no tool reads from it (the
    input and object hashes, the data member proof and each row's per-copy "objects" with their
    byte hashes and comparison stems). build/objdiff/summary.json keeps the whole report."""
    kept = {k: v for k, v in report.items() if k not in ("inputs", "objects", "data_member_proof")}
    for kind in ("functions", "data"):
        kept[kind] = [{k: v for k, v in row.items() if k != "objects"} for row in report[kind]]
    return kept


def write_committed(path, report):
    """Write matching.json with one list entry (function, data symbol, ...) per line, so a rebuild
    diffs by row; rows keep the address order of config/symbols.csv."""
    parts = []
    for key, value in committed(report).items():
        if isinstance(value, list) and value:
            text = "[\n" + ",\n".join("    " + json.dumps(item) for item in value) + "\n  ]"
        else:
            text = json.dumps(value, indent=2).replace("\n", "\n  ")
        parts.append(f"  {json.dumps(key)}: {text}")
    Path(path).write_text("{\n" + ",\n".join(parts) + "\n}\n")


def refresh(path=None):
    """Re-record the input, object and member-proof hashes in build/objdiff/summary.json for objects that
    kept their code, data and relocations (tools/proof.py checks that first); every comparison result
    stays as it is. matching.json carries none of these hashes; only a new link order changes it, in the
    layout numbers."""
    path = Path(path or OUT / "summary.json")
    config = project()
    report = json.loads((ROOT / "matching.json").read_text())
    # A fresh clone has no summary yet: start it from the committed report.
    result = json.loads(path.read_text()) if path.is_file() else report
    objects = compiled_objects()
    result["inputs"] = input_hashes(config)
    result["objects"] = object_hashes(objects)
    if "data_members" in report:
        if __package__:
            from .data_members import evaluate_members
        else:
            from tools.data_members import evaluate_members
        records = load_symbols()
        grouped = prepare_code_group_objects(objects, load_code_groups(config), records)
        members, proof = evaluate_members(config, grouped, records, config["target"], retail(config["target"]))
        if members != report["data_members"]:
            raise ValueError("Typed data members changed: run tools/match.py --update")
        result["data_member_proof"] = repository_paths(proof)
    layout = linkorder.layout_progress(report["functions"])
    if any(report["progress"].get(field) != value for field, value in layout.items()):
        report["progress"].update(layout)
        write_committed(ROOT / "matching.json", report)
        update_badge(report["progress"])
    result["progress"] = report["progress"]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(result, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true", help="Update matching.json, the README badges and config/functions-open.csv")
    parser.add_argument("--function", help="Show one function by linker name, C shorthand or original VA")
    parser.add_argument("--require-match", action="store_true", help="Fail if any selected implemented symbol differs")
    args = parser.parse_args()
    if args.update and args.function:
        parser.error("A filtered comparison cannot update overall progress")
    config = project()
    target = config["target"]
    records = load_symbols()
    selected = records
    if args.function:
        selected = [r for r in records if args.function in
                    (display_name(r["symbol"]), r["symbol"],
                     f"0x{r['address']:08x}" if r["address"] is not None else None)]
        addressed = [r for r in selected if r["address"] is not None]
        selected = addressed or selected
        if len(selected) != 1:
            raise ValueError(f"Expected one function for {args.function!r}; found {len(selected)}")
        if selected[0]["address"] is None:
            raise ValueError(f"{selected[0]['symbol']!r} is recorded as inlined, part of its caller; "
                             "no standalone original address is established. Compare the caller instead")
    pe = retail(target)
    cli, cli_pin = objdiff()
    OUT.mkdir(parents=True, exist_ok=True)
    # Per-function analysis keyed by (address, target bytes, relocated base bytes): an unchanged
    # function's comparison objects are not rewritten and capstone does not run on it again, so a
    # rebuild that changes few objects is checked in seconds. The analysis is deterministic for given
    # bytes, so the cache only depends on the pinned tool versions. An entry also vouches for the
    # comparison objects on disk: whoever rewrites them must store the cache (stored_comparisons); the
    # format number retires caches written before --function runs did that.
    cache_path = OUT / "comparison-cache.json"
    cache_key = f"2|{cli_pin.get('version')}|{cli_pin.get('sha256')}"
    cache = {}
    if cache_path.is_file():
        stored = json.loads(cache_path.read_text())
        if stored.get("key") == cache_key:
            cache = stored["results"]
    fresh = {}
    objects = compiled_objects()
    from tools.candidate_only import load as load_candidate_only
    candidate_only = load_candidate_only(config, objects, records)
    objects = prepare_code_group_objects(objects, load_code_groups(config), records)
    # Index each object's definitions once (an analysis snapshot), not on every symbol lookup.
    objects = {unit: _COFFAnalysis(obj) if type(obj) is COFF else obj for unit, obj in objects.items()}
    definition_index = DefinitionIndex(objects)
    for unit, (obj, names) in library_objects().items():
        definition_index.add_library(unit, obj, names)
    members, member_proof, migrations, restorations = [], None, [], []
    if "data_members" in config and not args.function:
        if __package__:
            from .data_members import evaluate_members, reviewed_migrations
        else:
            from tools.data_members import evaluate_members, reviewed_migrations
        members, member_proof = evaluate_members(config, objects, records, target, pe)
    if not args.function:
        previous = ROOT / "matching.json"
        if previous.is_file():
            previous_report = json.loads(previous.read_text())
            if "data_members" in config or previous_report.get("data_members"):
                if __package__:
                    from .data_members import reviewed_migrations
                else:
                    from tools.data_members import reviewed_migrations
                standalone = {r["symbol"]: (r["address"], r["size"]) for r in records
                              if r["address"] is not None and r["size"]}
                migrations = reviewed_migrations(previous_report, members, standalone, restorations)
    externals = external_symbols(pe, records, objects, definition_index=definition_index)
    bindings = bindings_for(records)
    name_of = fingerprint.namer(records)
    # Normalise the bindings once, not on every relocation.
    prepared = _PreparedBindings(bindings)
    written = {path.name for path in OUT.iterdir()}
    units, functions, data, inlined = [], [], [], []
    code_components = []
    for record in selected:
        symbol, va = record["symbol"], record["address"]
        if va is None:
            if symbol not in bindings and definition_index.definitions_for(symbol):
                raise ValueError(f"{symbol!r}: compiled standalone definition has only an inlined mapping; "
                                 "no standalone original address is established. Keep the code in its "
                                 "caller, or recover a standalone address and size in config/symbols.csv")
            inlined.append({"name": display_name(symbol), "symbol": symbol, "address": None,
                            "ctype": record["ctype"], "status": "inlined"})
            continue
        if (va, symbol) in externals:
            if args.function:
                raise ValueError(f"{symbol!r} is an external {externals[(va, symbol)]['kind']}; "
                                 "external declarations are excluded from reconstruction matching")
            continue
        definitions = definition_index.definitions_for(symbol)
        kinds = definition_index.kinds_for(symbol)
        if len(kinds) > 1:
            raise ValueError(f"Linker name {symbol!r} identifies both code and data")
        # For unknown symbols, the original code range identifies inventory
        # coverage only. An absent definition can never contribute a match.
        is_function = kinds.pop() if kinds else (
            number(target["text_va"]) <= va < number(target["text_va"]) + number(target["text_size"]))
        if args.function and not is_function:
            raise ValueError(f"{symbol!r} is data, not a function")
        components = [(unit, obj.code_component(symbol)) for unit, obj in definitions]
        if components and any(component is not None for _, component in components):
            if not all(component is not None for _, component in components):
                raise ValueError(f"{symbol!r}: internal EH membership must be validated for every owner")
            if args.function:
                raise ValueError(f"{symbol!r}: internal EH point has no independent extent; compare its parent group")
            code_components.append({"symbol": symbol, "address": f"0x{va:08x}",
                                    "status": "compared in parent group", "target_size": None,
                                    "owners": [{"unit": unit, **component} for unit, component in components]})
            continue
        row = {"name": display_name(symbol), "symbol": symbol,
               "address": f"0x{record['address']:08x}",
               "units": [unit for unit, _ in definitions], "target_size": record["size"],
               "exact_match": False, "objects": []}
        (functions if is_function else data).append(row)
        if not record["size"]:
            row["status"] = "unknown size"
            continue
        if not definitions:
            row["status"] = "not implemented"
            continue
        if candidate_only is not None:
            uncompared = []
            for unit, obj in definitions:
                extract = obj.extract_function if is_function else obj.extract_data
                references = candidate_only.uncompared_references(unit, obj, extract(symbol), va, bindings)
                if references:
                    uncompared.append({"unit": unit, "references": references})
            if uncompared:
                row["status"] = "uncompared candidate-only relocations"
                row["candidate_only_references"] = uncompared
                continue
        if is_function and len(definitions) > 1:
            definitions = linked_first(definitions, linkorder.source_keys())
        for copy, (unit, obj) in enumerate(definitions):
            result = {"unit": unit}
            if not is_function:
                result.update(compare_data(pe, obj, symbol, va, record["size"], prepared))
            else:
                original = pe.read_va(va, record["size"])
                base, relocations = relocate_function(obj, symbol, va, prepared)
                if obj.code_group(symbol) is not None:
                    row["region_kind"] = "complete_code_group"
                stem = f"{va:08x}-" + digest((unit + symbol).encode())[:12]
                result.update({"base_size": len(base), "exact_match": original == base,
                               "target_sha256": digest(original), "base_sha256": digest(base),
                               "relocation_count": len(relocations), "comparison_unit": stem})
                key = f"{va:08x}|{result['target_sha256']}|{result['base_sha256']}"
                hit = cache.get(key)
                original_path, base_path = OUT / (stem + ".target.obj"), OUT / (stem + ".base.obj")
                # objdiff itself runs over every unit (it takes under a second), so the aggregate in its
                # report stays exact; only the comparison objects and the capstone analysis are cached.
                units.append({"name": stem, "target_path": original_path.name, "base_path": base_path.name})
                if hit is None or hit.get("stem") != stem or not {original_path.name, base_path.name} <= written:
                    write_function(original_path, symbol, va, original)
                    write_function(base_path, symbol, va, base)
                if hit is None:
                    hit = {"stem": stem}
                    if original != base:
                        both = [diffclass.disassemble(code, va) for code in (original, base)]
                        hit.update(diffclass.describe(*both))
                        hit["idioms"] = idiomscan.signatures(*map(diffclass.plain, both))
                fresh[key] = hit
                if original != base and copy == 0:
                    row.update({k: v for k, v in hit.items() if k != "stem"})
                if original != base and copy == 0:
                    # Not cached: the hints carry symbol names, which change without the bytes.
                    row.update(fingerprint.fields(original, base, va, name_of))
            row["objects"].append(result)
        row["exact_match"] = all(result["exact_match"] for result in row["objects"])
        if is_function and row["objects"][0]["exact_match"] and not row["exact_match"]:
            row["exact_match"] = True
            row["dropped_copies_differ"] = [r["unit"] for r in row["objects"] if not r["exact_match"]]
        row["status"] = "exact" if row["exact_match"] else "different"
    (OUT / "objdiff.json").write_text(json.dumps({"build_target": False, "build_base": False,
                                                 "units": units}, indent=2) + "\n")
    report = None
    if units:
        report_path = OUT / "report.json"
        run([cli, "report", "generate", "-p", OUT, "-o", report_path])
        report = json.loads(report_path.read_text())
        percentages = {(u["name"], f["name"]): objdiff_percent(f)
                       for u in report["units"] for f in u.get("functions", [])}
        for row in functions:
            for result in row["objects"]:
                key = (result["comparison_unit"], row["symbol"])
                if key not in percentages:
                    raise ValueError(f"objdiff omitted function {row['symbol']}")
                result["objdiff_percent"] = percentages[key]
            scores = [r["objdiff_percent"] for r in row["objects"]]
            if scores:
                row["objdiff_percent"] = scores[0]
    cache_path.write_text(json.dumps({"key": cache_key,
                                      "results": stored_comparisons(cache, fresh, partial=bool(args.function))}))
    data_rows = {row["symbol"]: row for row in data}
    for restored in restorations:
        row = data_rows.get(restored["restored_symbol"])
        if row is None or not row["exact_match"]:
            raise ValueError("Previously exact data member restored as a standalone definition is not exact: "
                             + restored["member_id"])
    for row in functions + data:
        similarity = row.get("objdiff_percent")
        score = f"; objdiff {similarity:.2f}%" if similarity is not None else ""
        print(f"{row['status']:16} {row['name']:32} {row['target_size']} bytes{score}")
    if externals:
        print(f"Excluded {len(externals)} imported address slots/thunks from reconstruction matching.")
    if inlined:
        print(f"Recorded {len(inlined)} inlined symbols as part of their callers; "
              "no standalone address or byte coverage is assigned.")
    result = {"format_version": 3, "target_sha256": target["sha256"],
              "compiler": load_json(ROOT / "config/toolchain.json")["version"],
              "objdiff_version": cli_pin["version"],
              "inputs": input_hashes(config),
              "objects": object_hashes(objects),
              "functions": functions, "data": data, "externals": list(externals.values()),
              "inlined": inlined}
    if candidate_only is not None:
        result["candidate_only"] = candidate_only.rows
    if code_components:
        result["code_components"] = code_components
    if not args.function:
        padding = padding_runs(functions, target, pe.read_va, externals.values(), data)
        result["progress"] = progress(functions, target, padding, data, externals.values())
        result["text_coverage"] = text_coverage(functions, target, externals.values(), padding, data)
        result["progress"].update(objdiff_progress(report, functions))
        if args.update:  # needs the linked executable's map, not only the objects
            result["progress"].update(linkorder.layout_progress(functions))
        member_ranges = [(number(r["address"]), r["target_size"]) for r in members
                         if r["target_size"] is not None]
        from tools.unmapped import data_alignments, vftable_locators
        member_ranges += vftable_locators(records, pe.read_va)
        result["progress"].update(mapping_progress(records, target, member_ranges))
        known = [(r["address"], r["size"]) for r in records if r["address"] is not None and r["size"]]
        data_padding = data_padding_runs(known + member_ranges, pe.sections, number(target["image_base"]),
                                         pe.read_data, data_alignments(records))
        result["progress"].update(section_mapping_progress(
            records, target, pe.sections, member_ranges,
            [(number(run["address"]), run["size"]) for run in padding] +
            [(run["address"], run["size"]) for run in data_padding]))
        result["progress"].update(code_name_progress(records, target))
        classes, disagreements = reproduced_inputs(records, member_ranges,
                                                   [(run["address"], run["size"]) for run in data_padding], data,
                                                   linked=args.update)
        result["progress"].update(reproduced_data(data_storage(pe.sections, number(target["image_base"])), classes))
        result["progress"]["reproduced_data_comparison"] = {
            "authority": "tools/datadiff.py (slot by slot, pointers by name) over the blob comparison of data rows",
            **disagreements}
        if "data_members" in config:
            result["data_members"] = members
            result["data_member_proof"] = member_proof
            result["data_member_migrations"] = migrations
            if restorations:
                result["data_member_restorations"] = restorations
            result["progress"]["matched_data_region_bytes"] = covered_bytes(
                [(number(r["address"]), r["target_size"]) for r in data + members
                 if r["exact_match"] and r["target_size"] is not None])
    result = repository_paths(result)
    (OUT / "summary.json").write_text(json.dumps(result, indent=2) + "\n")
    if args.update:
        update_badge(result["progress"])
        write_committed(ROOT / "matching.json", result)
        fingerprint.write_open(functions)  # config/functions-open.csv: one row per differing function
        stats = result["progress"]
        print(f"Objdiff fuzzy: {stats['objdiff_fuzzy_percent']:.3f}% across "
              f"{stats['objdiff_total_code']} compared original code bytes")
        print(f"Fuzzy code coverage: {stats['fuzzy_coverage_percent']:.3f}% of {stats['fuzzy_denominator_bytes']} "
              "original code bytes (.text without alignment padding, text data and import thunks)")
        print(f"Exact code: {stats['matched_code_bytes']}/{stats['text_bytes']} bytes "
              f"({stats['matching_percent']:.3f}% of original .text)")
        print(f"Exact code with padding: {stats['matched_code_with_padding_bytes']}/{stats['text_bytes']} bytes "
              f"({stats['matching_with_padding_percent']:.3f}%; {stats['matched_padding_bytes']} of "
              f"{stats['padding_bytes']} alignment padding bytes follow exact functions)")
        print(f"Exact match (README): {stats['exact_match_bytes']}/{stats['exact_match_total_bytes']} bytes "
              f"({stats['exact_match_percent']:.3f}%; with exact text data, without {stats['import_thunk_bytes']} "
              "bytes of import thunks and their padding)")
        print(f"Functions by address: {stats['exact_functions']}/{stats['functions']} exact; game "
              f"{stats['exact_game_functions']}/{stats['game_functions']} "
              f"({stats['differing_game_functions']} differ, {stats['unwritten_game_functions']} unwritten), "
              f"library {stats['exact_library_functions']}/{stats['library_functions']}")
        print(f"Layout match: {stats['layout_matched_functions']}/{stats['layout_functions']} functions followed by "
              f"the same function at the same distance ({stats['layout_match_percent']:.3f}%)")
        for kind, label in (("code", "code"), ("file_backed_data", "file-backed data"),
                            ("zero_fill_data", "zero-fill/BSS")):
            print(f"Mapped {label}: {stats[f'mapping_{kind}_bytes']}/"
                  f"{stats[f'mapping_{kind}_total_bytes']} bytes "
                  f"({stats[f'mapping_{kind}_percent']:.3f}% of original section storage; "
                  f"{stats.get(f'mapping_{kind}_with_padding_percent', 0.0):.3f}% with proven alignment padding)")
        print(f"Mapped code under real names: {stats['mapping_code_named_bytes']} bytes "
              f"({stats['mapping_code_named_percent']:.3f}%); under address names: "
              f"{stats['mapping_code_address_named_bytes']} bytes ({stats['mapping_code_address_named_percent']:.3f}%, "
              f"{stats['mapping_code_address_named_functions']} functions)")
        for kind, label in (("file_backed_data", "file-backed data"), ("zero_fill_data", "zero-fill/BSS")):
            parts = ", ".join(f"{name} {stats[f'reproduced_{kind}_{name}_bytes']}" for name, _ in REPRODUCED_CLASSES)
            print(f"Reproduced {label}: {stats[f'reproduced_{kind}_bytes']}/{stats[f'reproduced_{kind}_total_bytes']} "
                  f"bytes ({stats[f'reproduced_{kind}_percent']:.3f}%; {parts})")
    if args.function and units:
        for unit in units:
            diff_path = OUT / (unit["name"] + ".diff.json")
            run([cli, "diff", "-1", OUT / unit["target_path"],
                 "-2", OUT / unit["base_path"], functions[0]["symbol"], "-o", diff_path])
            diff = json.loads(diff_path.read_text())
            print_diff(diff, functions[0]["symbol"])
    print("Local comparison objects and reports: build/objdiff/")
    return int(args.require_match and any(r["units"] and not r["exact_match"] for r in functions + data))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        print(f"match: {error}", file=sys.stderr)
        sys.exit(2)
