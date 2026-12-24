#!/usr/bin/env python3
"""Identify statically linked VC8 runtime and DirectX SDK functions in the retail executable.

The original was linked with /MT against the same VC8 SP1 libcmt.lib/libcpmt.lib
that the pinned toolchain ships, and with the August 2007 DirectX SDK's dxerr9.lib. This
scans every function in those archives, finds the ones that occur exactly once in
unmapped retail code (relocation fields masked), or whose several occurrences are
told apart by the linker keeping a member's functions in object order,
or that tile the code between two placed functions of their member, or whose
relocations point exactly at names the map binds (short runtime functions with
many masked twins, at a decoded unmapped extent of their length),
derives each relocation target's address from the retail bytes, and accepts a
function only if it then compares byte-exact through the matcher's relocation
code. Address-name rows and rows named after a runtime function nothing defines
hold no compared code: a function proven there takes the row over. Accepted
functions and derived symbols are added to config/symbols.csv;
the archive members are recorded in config/library-objects.json so match.py
compares them like compiled sources.
"""
import argparse
import bisect
import csv
import io
import json
from pathlib import Path
import re
import struct
import sys

if __package__:
    from ..binary import COFF, BinaryError, relocate_function
    from ..lib import (ROOT, archive_members, archive_path, bindings_for, compiled_objects, library_entries,
                      library_member_path, load_symbols, prepare_member, project, retail)
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from tools.binary import COFF, BinaryError, relocate_function
    from tools.lib import (ROOT, archive_members, archive_path, bindings_for, compiled_objects, library_entries,
                           library_member_path, load_symbols, prepare_member, project, retail)

ARCHIVES = ("libcmt.lib", "libcpmt.lib", "dxsdk/DxErr9.lib")
MAX_HITS = 32  # masked occurrences kept per function for object-order placement
MIN_UNANCHORED = 8  # shorter functions are placed only where the map already binds their name
CONFIG = ROOT / "config/library-objects.json"


def import_types(names):
    """SDK prototypes for import slots, as `RET (__stdcall *)(ARGS)`."""
    if not names:
        return {}
    import clang.cindex as ci
    from tools.check import analysis_configuration
    _, overlay, flags = analysis_configuration()
    probe = ROOT / "build/lib/imports.c"
    probe.parent.mkdir(parents=True, exist_ok=True)
    probe.write_text("#include <windows.h>\n")
    unit = ci.Index.create().parse(str(probe), args=[*flags, "-ivfsoverlay", str(overlay), "-x", "c"])
    wanted = {n.removeprefix("__imp__").split("@", 1)[0]: n for n in names}
    result = {}
    for cursor in unit.cursor.get_children():
        if cursor.kind == ci.CursorKind.FUNCTION_DECL and cursor.spelling in wanted:
            args = ", ".join(a.type.spelling for a in cursor.get_arguments()) or "void"
            result[wanted[cursor.spelling]] = f"{cursor.result_type.spelling} (__stdcall *)({args})"
    missing = sorted(set(names) - set(result))
    if missing:
        raise ValueError(f"No SDK prototype for {', '.join(missing)}")
    return result


def code_ranges(records):
    ranges = sorted((r["address"], r["address"] + r["size"]) for r in records if r["address"] and r["size"])
    merged = []
    for start, end in ranges:
        if merged and start <= merged[-1][1]:
            merged[-1][1] = max(merged[-1][1], end)
        else:
            merged.append([start, end])
    return merged


def overlaps(ranges, start, end):
    i = bisect.bisect_right([r[0] for r in ranges], end - 1) - 1
    return i >= 0 and ranges[i][1] > start


def adjacent(code, text_va, end, start):
    """True when `start` follows code ending at `end` directly or after int3 alignment fill."""
    gap = start - end
    return 0 <= gap < 16 and code[end - text_va:start - text_va] == b"\xcc" * gap


MAX_BETWEEN = 12  # functions a neighbour search may step over


def place_by_order(sequences, code, text_va, anchors=None):
    """Resolve functions with several masked hits by their neighbours in the same member.

    `sequences` holds, per archive member, its functions in COFF section order as
    dicts with `hits` (candidate VAs) and `size`. A function with several hits is
    placed at the one hit that directly follows the placed previous function, or
    directly precedes the placed next one; the linker keeps a member's COMDAT
    functions in object order. A function whose name `anchors` (the symbol map)
    already binds to one of its hits is placed there; an `anchor_only` item (a
    mapped near-miss without hits) only marks its mapped address for its
    neighbours. Functions shorter than MIN_UNANCHORED bytes are placed only by an
    anchor.

    Functions in between may be absent from this member's layout: removed as
    unreferenced, or (`shared` COMDATs defined by several members) laid out with
    another member. A neighbour search steps over up to MAX_BETWEEN of them, each
    either absent or present at one of its hits, but only a placed function this
    member alone defines anchors it. Returns {id(item): va}, anchor-only items
    included.
    """
    anchors = anchors or {}
    placed = {}
    for sequence in sequences:
        for item in sequence:
            anchor = anchors.get(item.get("symbol"))
            if anchor in item["hits"] or (item.get("anchor_only") and anchor is not None):
                placed[id(item)] = anchor
            elif len(item["hits"]) == 1 and item["size"] >= MIN_UNANCHORED:
                placed[id(item)] = item["hits"][0]

    def is_anchor(item):
        return id(item) in placed and not item.get("shared")

    def ends_after(end, between):
        ends = {end}
        for other in between:
            ends |= {h + other["size"] for e in ends for h in other["hits"] if adjacent(code, text_va, e, h)}
        return ends

    def starts_before(start, between):
        starts = {start}
        for other in reversed(between):
            starts |= {h for s in starts for h in other["hits"] if adjacent(code, text_va, h + other["size"], s)}
        return starts

    changed = True
    while changed:
        changed = False
        for sequence in sequences:
            for i, item in enumerate(sequence):
                if id(item) in placed or item["size"] < MIN_UNANCHORED or not item["hits"]:
                    continue
                fits = set()
                j = i - 1
                while j >= 0 and not is_anchor(sequence[j]) and i - j <= MAX_BETWEEN:
                    j -= 1
                if j >= 0 and is_anchor(sequence[j]):
                    for end in ends_after(placed[id(sequence[j])] + sequence[j]["size"], sequence[j + 1:i]):
                        fits.update(h for h in item["hits"] if adjacent(code, text_va, end, h))
                k = i + 1
                while k < len(sequence) and not is_anchor(sequence[k]) and k - i <= MAX_BETWEEN:
                    k += 1
                if k < len(sequence) and is_anchor(sequence[k]):
                    for start in starts_before(placed[id(sequence[k])], sequence[i + 1:k]):
                        fits.update(h for h in item["hits"] if adjacent(code, text_va, h + item["size"], start))
                if len(fits) == 1:
                    placed[id(item)] = fits.pop()
                    changed = True
    return placed


def masked_match(item, code, text_va, va):
    """True when `item`'s bytes, relocation fields masked, are the retail bytes at `va`."""
    raw = item["region"]["bytes"]
    offset = va - text_va
    if offset < 0 or offset + len(raw) > len(code):
        return False
    masked = item.setdefault("_masked", {i for r in item["region"]["relocations"]
                                         for i in range(r["offset"], r["offset"] + 4)})
    return all(i in masked or code[offset + i] == byte for i, byte in enumerate(raw))


def place_between(sequences, placed, code, text_va, mapped_starts=None, mapped_ends=None):
    """Place the unplaced functions between two placed neighbours of one member by tiling.

    The linker keeps a member's functions in object order, so the code between
    two placed functions of a member is the functions between them in the
    member, each either present (its masked bytes at the cursor, after int3
    fill) or absent (removed as unreferenced). Short functions (`jmp` tails,
    one-instruction setters) have too many masked hits to place by themselves;
    here each is tried at one address only. A tiling is accepted only when it
    ends exactly where the next placed function starts and is the only one
    (tried greedily, then checked by backtracking). With `mapped_starts` (sorted
    starts of mapped code), the functions after a member's last placed one tile
    up to the next mapped start the same way; with `mapped_ends` (sorted ends of
    mapped code), the functions before its first placed one tile from the last
    mapped end before it (fpinit.obj's one-byte `_fpclear`). Returns
    {id(item): va} of the newly placed functions.
    """
    result = {}
    for sequence in sequences:
        # A COMDAT several members define may be laid out with another member.
        indices = [i for i, item in enumerate(sequence) if id(item) in placed and not item.get("shared")]
        spans = [(sequence[i + 1:k], placed[id(sequence[i])] + sequence[i]["size"], placed[id(sequence[k])])
                 for i, k in zip(indices, indices[1:])]
        if indices and mapped_starts and indices[-1] + 1 < len(sequence):
            last = indices[-1]
            end = placed[id(sequence[last])] + sequence[last]["size"]
            following = bisect.bisect_left(mapped_starts, end)
            if following < len(mapped_starts):
                spans.append((sequence[last + 1:], end, mapped_starts[following]))
        if indices and mapped_ends and indices[0] > 0:
            first = placed[id(sequence[indices[0]])]
            preceding = bisect.bisect_right(mapped_ends, first) - 1
            if preceding >= 0:
                spans.append((sequence[:indices[0]], mapped_ends[preceding], first))
        for between, start, stop in spans:
            if not between or len(between) > MAX_BETWEEN:
                continue
            if stop <= start:
                continue
            tilings = []

            def tile(j, cursor, chosen):
                if len(tilings) > 1:
                    return
                if j == len(between):
                    if adjacent(code, text_va, cursor, stop):
                        tilings.append(list(chosen))
                    return
                item = between[j]
                for fill in range(16):
                    va = cursor + fill
                    if fill and code[va - 1 - text_va] != 0xcc:
                        break
                    if va + item["size"] <= stop and masked_match(item, code, text_va, va):
                        chosen.append((item, va))
                        tile(j + 1, va + item["size"], chosen)
                        chosen.pop()
                        break
                tile(j + 1, cursor, chosen)
            tile(0, start, [])
            if len(tilings) == 1:
                for item, va in tilings[0]:
                    if id(item) not in placed:
                        result[id(item)] = va
    return result


def decoded_extents():
    """(start, end) of the unmapped functions tools/unmapped.py decodes."""
    from tools.unmapped import Context, function_extents, member_ranges
    config = project()
    ctx = Context(retail(config["target"]), load_symbols(), member_ranges())
    return [(e.start, e.end) for e in function_extents(ctx) if e.kind == "function"]


def place_by_references(sequences, placed, code, text_va, bindings, extents):
    """Place a function at a decoded unmapped extent its relocations prove.

    Short runtime functions (`mov eax, [__crtheap]; ret`) have masked twins in
    many members. At a decoded extent of exactly the function's length whose
    masked bytes match, every relocation target read from retail must be the
    address the map binds that name to (at least one), and the function's own
    name must be unbound. Accepted only when exactly one function of all
    members satisfies this at that extent. Returns {id(item): va}.
    """
    by_size = {}
    for sequence in sequences:
        for item in sequence:
            if id(item) not in placed and item["symbol"] not in bindings:
                by_size.setdefault(item["size"], []).append(item)
    result = {}
    for start, end in extents:
        fits = []
        for item in by_size.get(end - start, ()):
            relocations = item["region"]["relocations"]
            if not relocations or not masked_match(item, code, text_va, start):
                continue
            c = {"region": item["region"], "obj": item["obj"], "va": start}
            targets = [(relocation["symbol"], address) for relocation, address in reference_fields(c, code, text_va)]
            if len(targets) == len(relocations) and all(bindings.get(name) == address for name, address in targets):
                fits.append(item)
        if len({item["symbol"] for item in fits}) == 1:
            result[id(fits[0])] = start
    return result


def near_miss(raw, masked, code, offset):
    """True when retail code at `offset` keeps this function's extent with few changed bytes.

    A mapped near-miss (a later runtime build changed a structure size) still
    marks where its member's neighbours sit, provided at most one byte in 16
    outside relocations differs.
    """
    if offset < 0 or offset + len(raw) > len(code):
        return False
    differing = sum(1 for i, byte in enumerate(raw) if i not in masked and code[offset + i] != byte)
    return differing <= len(raw) // 16


def references(c, code, text_va):
    """(name, address) of each named relocation target of a placed candidate, read from retail."""
    for relocation, address in reference_fields(c, code, text_va):
        yield relocation["symbol"], address


def reference_fields(c, code, text_va):
    """(relocation, address) of each named relocation target, read from retail."""
    for relocation in c["region"]["relocations"]:
        name = relocation["symbol"]
        ref = c["obj"].symbol_by_index[relocation["symbol_index"]]
        if name.startswith((".", "$")):
            continue  # section symbols and compiler labels are not unique names
        if ref["section"] > 0 and ref["section"] == c["region"]["symbol"]["section"]:
            continue  # same-section labels relocate from the function's own address
        offset = relocation["offset"]
        addend = struct.unpack_from("<I", c["region"]["bytes"], offset)[0]
        value = struct.unpack_from("<I", code, c["va"] - text_va + offset)[0]
        if relocation["type"] == 20:
            address = (c["va"] + offset + 4 + value - addend) & 0xffffffff
        else:
            address = (value - addend) & 0xffffffff
        yield relocation, address


ADDRESS_NAME = re.compile(r"_fun_([0-9a-f]{8})")


def open_rows(records, credited, library_names):
    """Sized code rows that hold an address for code nobody defines yet.

    An address name (`_fun_XXXXXXXX` at its own address) bounds code whose name is
    unknown; a row named after a runtime function that neither our sources nor
    library-objects.json define names code that nothing compares. Both may be a
    library function's code: such a row is replaced or completed when one is
    accepted there.
    """
    result = []
    for record in records:
        if record["address"] is None or not record["size"]:
            continue
        name = ADDRESS_NAME.fullmatch(record["symbol"])
        if name and int(name.group(1), 16) == record["address"] \
                or record["symbol"] in library_names and record["symbol"] not in credited:
            result.append(record)
    return result


def settle_rows(accepted, rows):
    """Keep the accepted functions that agree with the open rows; say what becomes of the rows.

    A function's own row is the open row at its address with its name or an address
    name; it takes the function's name and extent (`_printf`'s row also held the
    `_printf_l` family after it). An address name inside a function is a piece of it
    (`__CIsqrt` holds the public label `_sqrt`). Any other open row that overlaps a
    function, after the own rows are resized, contradicts it. Returns the kept
    functions and {(address, symbol): c} of the rows each replaces.
    """
    accepted = list(accepted)
    while True:
        own = {}
        for c in accepted:
            for record in rows:
                if record["address"] == c["va"] and (record["symbol"] == c["symbol"]
                                                     or ADDRESS_NAME.fullmatch(record["symbol"])):
                    own[(record["address"], record["symbol"])] = c
        replaced, kept = {}, []
        for c in accepted:
            start, end = c["va"], c["va"] + c["size"]
            pieces, ok = {}, True
            for record in rows:
                key = (record["address"], record["symbol"])
                a = record["address"]
                b = a + (own[key]["size"] if key in own else record["size"])
                if b <= start or a >= end:
                    continue
                if own.get(key) is c:
                    pieces[key] = c
                elif key not in own and start < a and b <= end and ADDRESS_NAME.fullmatch(record["symbol"]):
                    pieces[key] = c
                else:
                    ok = False
            if ok:
                kept.append(c)
                replaced.update(pieces)
        if len(kept) == len(accepted):
            return kept, replaced
        accepted = kept


def interior_labels(c):
    """{offset: name} of the member's public labels inside a function (`_sqrt` in `__CIsqrt`)."""
    symbol = c["region"]["symbol"]
    return {s["value"] - symbol["value"]: s["name"] for s in c["obj"].defined_symbols()
            if s["section"] == symbol["section"] and s["storage_class"] == 2
            and symbol["value"] < s["value"] < symbol["value"] + c["size"]}


def functions_at(records):
    """{address: names} of the sized code rows of the symbol map."""
    result = {}
    for record in records:
        if record["address"] is not None and record["size"]:
            result.setdefault(record["address"], set()).add(record["symbol"])
    return result


def displaced_calls(c, occupants, code, text_va):
    """Direct-call targets of a placed candidate that the map gives to another function.

    A/W twins (`_getenv`/`__wgetenv`, `_fopen_s`/`__wfopen_s`) have equal masked
    bytes and differ only in the names they call. A REL32 target read from retail
    that the map already holds as a different function cannot be this twin's
    callee, so that twin is not the linked copy.
    """
    for relocation, address in reference_fields(c, code, text_va):
        name = relocation["symbol"]
        if relocation["type"] == 20 and address in occupants and name not in occupants[address]:
            yield name, address


def linked_owners(names, defined, linked):
    """Names several alternative members define whose one linked member is known.

    `defined` maps a name to its (archive, index, comdat) definitions and `linked`
    holds the members known to be in the image. The startup variants each define
    ___app_type; only one of them is linked, so the name binds to its copy.
    """
    result = set()
    for name in names:
        members = {(a, i) for a, i, comdat in defined.get(name, ()) if not comdat}
        if len(members) > 1 and len(members & linked) == 1:
            result.add(name)
    return result


def resolve_claims(candidates, bindings, code, text_va):
    """Keep one of several functions claiming one address only when it is referenced there.

    A/W and similar twins compile to equal masked bytes, so both match where only one
    was linked. A claimant is kept when the map, or a relocation of an already
    unambiguous candidate, refers to its name at that address and to no rival's.
    Failing that, it is kept when it alone sits `beside` a settled neighbour of its
    own member: `__CIsin_default` directly after `__CIsin`, while its asin/tan twins
    follow only their own `__CIasin`/`__CItan` twins of `__CIsin`, which lose there.
    """
    claims = {}
    for c in candidates:
        claims.setdefault(c["va"], []).append(c)
    settled = [group[0] for group in claims.values() if len(group) == 1]
    open_groups = {va: group for va, group in claims.items() if len(group) > 1}
    while open_groups:
        support = {}
        for c in settled:
            for name, address in references(c, code, text_va):
                if name != c["symbol"]:
                    support.setdefault(name, set()).add(address)
        progress = False
        for va, group in list(open_groups.items()):
            backed = [c for c in group if va in support.get(c["symbol"], ()) or bindings.get(c["symbol"]) == va]
            if not backed:
                neighbours = {c["item"] for c in settled if "item" in c}
                backed = [c for c in group if neighbours.intersection(c.get("beside", ()))]
            if len(backed) == 1:
                settled.append(backed[0])
                del open_groups[va]
                progress = True
        if not progress:
            break
    order = {id(c): i for i, c in enumerate(candidates)}
    return sorted(settled, key=lambda c: order[id(c)])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="Update symbols.csv and library-objects.json")
    args = parser.parse_args()
    config = project()
    target = config["target"]
    pe = retail(target)
    text_va, text_size = int(target["text_va"], 16), int(target["text_size"], 16)
    code = pe.read_va(text_va, text_size)
    records = load_symbols()
    bindings = bindings_for(records)
    ours = set()
    for obj in compiled_objects().values():
        ours.update(s["name"] for s in obj.defined_symbols())

    # Pass 1: masked occurrences in unmapped code; several hits are kept for
    # object-order placement.
    candidates, defined, sequences = [], {}, []
    for archive in ARCHIVES:
        path = archive_path(archive)
        for index, member, body in archive_members(path):
            file = library_member_path(archive, index, body)
            try:
                obj = prepare_member(COFF(file), archive, index)
                symbols = obj.defined_symbols()
            except BinaryError:
                continue
            for symbol in symbols:
                # COMDAT copies and common (section 0) allocations fold into one definition.
                comdat = bool(obj.sections[symbol["section"] - 1]["characteristics"] & 0x1000) \
                    if symbol["section"] > 0 else True
                defined.setdefault(symbol["name"], set()).add((archive, index, comdat))
            sequence, starts = [], set()
            for symbol in sorted(symbols, key=lambda s: (s["section"], s["value"])):
                if not symbol["type"] & 0x20:
                    continue
                # An assembler alias (__NLG_Dispatch2/__NLG_Dispatch) is one function: the
                # first label in symbol-table order names it.
                if (symbol["section"], symbol["value"]) in starts:
                    continue
                starts.add((symbol["section"], symbol["value"]))
                try:
                    region = obj.extract_function(symbol["name"])
                except BinaryError:
                    continue
                raw = region["bytes"]
                masked = set()
                for relocation in region["relocations"]:
                    masked.update(range(relocation["offset"], relocation["offset"] + 4))
                pattern = b"".join(b"." if i in masked else re.escape(raw[i:i + 1]) for i in range(len(raw)))
                hits = []
                for match in re.finditer(pattern, code, re.S):
                    hits.append(text_va + match.start())
                    if len(hits) > MAX_HITS:
                        break
                anchor = bindings.get(symbol["name"])
                if len(hits) > MAX_HITS and anchor is not None and 0 <= anchor - text_va <= len(code) - len(raw) \
                        and re.compile(pattern, re.S).match(code, anchor - text_va):
                    hits = [anchor]  # too common to place by order, but the map binds the name here
                sequence.append({"archive": archive, "index": index, "member": member, "file": file, "obj": obj,
                                 "symbol": symbol["name"], "hits": hits, "size": len(raw), "region": region,
                                 "_masked": masked})
            sequences.append(sequence)
    # Code the map gives to other functions is not this one's; open rows hold code nobody defines.
    credited = ours | {name for entry in library_entries() for name in entry["symbols"]}
    unclaimed = open_rows(records, credited, defined)
    claimed = {(r["address"], r["symbol"]) for r in unclaimed}
    mapped = code_ranges([r for r in records if (r["address"], r["symbol"]) not in claimed])
    for sequence in sequences:
        for item in sequence:
            anchor = bindings.get(item["symbol"])
            item["hits"] = [h for h in item["hits"] if h == anchor or not overlaps(mapped, h, h + item["size"])]
            if not item["hits"] or len(item["hits"]) > MAX_HITS:
                # Not placeable itself: a gap its neighbours may step over, or, when the
                # map binds this near-miss with the same layout, an anchor for them.
                item["hits"] = []
                item["anchor_only"] = anchor is not None and \
                    near_miss(item["region"]["bytes"], item["_masked"], code, anchor - text_va)
    for sequence in sequences:
        for item in sequence:
            item["shared"] = len({(a, i) for a, i, _ in defined.get(item["symbol"], ())}) > 1
    placed = place_by_order(sequences, code, text_va, bindings)
    placed.update(place_between(sequences, placed, code, text_va, sorted(a for a, _ in mapped),
                                sorted(b for _, b in mapped)))
    placed.update(place_by_references(sequences, placed, code, text_va, bindings, decoded_extents()))
    for sequence in sequences:
        for i, item in enumerate(sequence):
            va = placed.get(id(item))
            if va is None or item.get("anchor_only") or overlaps(mapped, va, va + item["size"]):
                continue
            beside = []
            if i and id(sequence[i - 1]) in placed and \
                    adjacent(code, text_va, placed[id(sequence[i - 1])] + sequence[i - 1]["size"], va):
                beside.append(id(sequence[i - 1]))
            if i + 1 < len(sequence) and id(sequence[i + 1]) in placed and \
                    adjacent(code, text_va, va + item["size"], placed[id(sequence[i + 1])]):
                beside.append(id(sequence[i + 1]))
            candidates.append({**item, "va": va, "item": id(item), "beside": beside})

    # Names must identify one definition: skip duplicates and anything our sources define.
    def single(name):
        """One definition, or COMDAT/common copies that the linker folds into it."""
        owners = defined.get(name, set())
        return len(owners) <= 1 or sum(not comdat for _, _, comdat in owners) <= 1
    # A name the map already holds at this address without an extent is completed;
    # a candidate whose references contradict the map is not the linked copy (this
    # tells A/W twins with equal masked bytes apart).
    unsized = {r["symbol"] for r in records if r["address"] is not None and not r["size"]}

    open_names = {r["symbol"] for r in unclaimed}

    def known(c):
        name = c["symbol"]
        return name not in bindings or (name in unsized | open_names and bindings[name] == c["va"])

    occupants = functions_at([r for r in records if (r["address"], r["symbol"]) not in claimed])

    def consistent(c):
        return all(bindings.get(name, address) == address for name, address in references(c, code, text_va)) \
            and not any(displaced_calls(c, occupants, code, text_va))
    seen = set()
    unique = []
    for c in candidates:
        if single(c["symbol"]) and c["symbol"] not in ours and known(c) and consistent(c) \
                and c["symbol"] not in seen:
            seen.add(c["symbol"])
            unique.append(c)
    candidates = resolve_claims(unique, bindings, code, text_va)
    # Pass 2: derive relocation targets from retail bytes; drop conflicting names.
    derived, own = {}, set()
    for c in candidates:
        derived.setdefault(c["symbol"], set()).add(c["va"])
        for name, address in references(c, code, text_va):
            derived.setdefault(name, set()).add(address)
            if (c["archive"], c["index"]) in {(a, i) for a, i, _ in defined.get(name, ())}:
                own.add(name)  # alternative startup members each define it; this one is linked
    # A name several alternative members define (the startup variants' ___app_type)
    # belongs to the one member that is linked: already recorded or placed now.
    linked = {(e["archive"], e["index"]) for e in library_entries()}
    linked.update((c["archive"], c["index"]) for c in candidates)
    own.update(linked_owners(derived, defined, linked))
    imports = {item["address"]: item for item in pe.imports()}
    owners = {}
    for name, addresses in derived.items():
        for address in addresses:
            owners.setdefault(address, set()).add(name)
    new_bindings = dict(bindings)
    for name, addresses in derived.items():
        if name in bindings or len(addresses) != 1 or not (single(name) or name in own):
            continue
        address = next(iter(addresses))
        if name.startswith("__imp__"):
            # An import slot must hold exactly this API in the retail import table.
            api = name.removeprefix("__imp__").split("@", 1)[0]
            if address not in imports or imports[address]["name"] != api:
                continue
        elif len(owners[address]) > 1:
            continue  # several names claim one address: an A/W twin or alias, not provable here
        new_bindings[name] = address

    # Pass 3: accept only functions that relocate to exactly the retail bytes.
    accepted = []
    for c in candidates:
        if new_bindings.get(c["symbol"]) != c["va"]:
            continue
        try:
            base, _ = relocate_function(c["obj"], c["symbol"], c["va"], new_bindings)
        except BinaryError:
            continue
        if base == code[c["va"] - text_va:c["va"] - text_va + len(base)]:
            accepted.append(c)
    # Two library functions at one address cannot both be right.
    claims = {}
    for c in accepted:
        claims.setdefault(c["va"], []).append(c)
    accepted = [c for c in accepted if len(claims[c["va"]]) == 1]
    accepted, replaced = settle_rows(accepted, unclaimed)
    # Bindings needed by accepted functions only.
    needed = {}
    for c in accepted:
        needed[c["symbol"]] = (c["va"], len(c["region"]["bytes"]))
        for relocation in c["region"]["relocations"]:
            name = relocation["symbol"]
            if name in new_bindings and name not in bindings and name not in needed:
                # Import address table slots are four-byte pointers.
                needed[name] = (new_bindings[name], 4 if name.startswith("__imp_") else None)
    ctypes = import_types([name for name in needed if name.startswith("__imp__")])
    total = sum(len(c["region"]["bytes"]) for c in accepted)
    print(f"Accepted {len(accepted)} runtime functions ({total} bytes); "
          f"{len(needed) - len(accepted)} derived references")
    if not args.write:
        for c in accepted:
            print(f"  {c['va']:#x} {len(c['region']['bytes']):>5} {c['member']} {c['symbol']}")
        return 0

    members = {(e["archive"], e["index"]): e for e in library_entries()}
    for c in accepted:
        entry = members.setdefault((c["archive"], c["index"]), {"archive": c["archive"], "index": c["index"],
                                                                 "member": c["member"], "symbols": []})
        if c["symbol"] not in entry["symbols"]:
            entry["symbols"].append(c["symbol"])
    CONFIG.write_text(json.dumps({
        "description": "Statically linked VC8 runtime and DirectX SDK code and named observed data views "
                       "from pinned archives; unknown native data allocations receive zero credit.",
        "entries": sorted(members.values(), key=lambda e: (e["archive"], e["index"]))}, indent=1) + "\n")
    # Address names an accepted function covers: its own row is renamed, a piece of it
    # becomes the member's public label there (without an extent) or goes.
    renamed = {}
    for (address, symbol), c in replaced.items():
        if not ADDRESS_NAME.fullmatch(symbol):
            continue  # a named own row is resized below
        if address == c["va"]:
            renamed[(address, symbol)] = (c["symbol"], str(c["size"]))
            needed.pop(c["symbol"], None)
        else:
            label = interior_labels(c).get(address - c["va"])
            free = label and bindings.get(label, address) == address
            renamed[(address, symbol)] = (label, "") if free else None
    path = ROOT / project()["symbols"]
    lines = path.read_text().splitlines()
    header, body = lines[0], lines[1:]
    kept = []
    for line in body:
        row = next(csv.reader([line], skipinitialspace=True))
        if row[0].strip() != "inlined" and (int(row[0], 16), row[1].strip()) in renamed:
            replacement = renamed[(int(row[0], 16), row[1].strip())]
            if replacement is None:
                continue
            row[1], row[2] = replacement
            quoted = io.StringIO()
            csv.writer(quoted, lineterminator="").writerow(row)
            line = quoted.getvalue()
        kept.append(line)
    body = kept
    for i, line in enumerate(body):
        row = next(csv.reader([line], skipinitialspace=True))
        name = row[1].strip()
        if name in needed and row[0].strip() != "inlined" and int(row[0], 16) == needed[name][0]:
            # Complete the extent of an existing unsized row; keep its recorded type.
            if needed[name][1]:
                row[2] = str(needed[name][1])
                quoted = io.StringIO()
                csv.writer(quoted, lineterminator="").writerow(row)
                body[i] = quoted.getvalue()
            del needed[name]
    for name, (address, size) in needed.items():
        quoted = io.StringIO()
        csv.writer(quoted, lineterminator="").writerow([f"0x{address:x}", name, size or "", ctypes.get(name, "")])
        body.append(quoted.getvalue())

    def sort_key(line):
        row = next(csv.reader([line], skipinitialspace=True))
        address = row[0].strip()
        return (address == "inlined", int(address, 16) if address != "inlined" else 0,
                row[1].strip() if address == "inlined" else "")
    body.sort(key=sort_key)
    path.write_text("\n".join([header, *body]) + "\n")
    if renamed:
        # Library functions are recorded in library-objects.json, not in the evidence ledger.
        ledger = ROOT / "config/code-evidence.csv"
        lines = ledger.read_text().splitlines(keepends=True)
        kept = lines[:1]
        for line in lines[1:]:
            row = next(csv.reader([line]))
            if (int(row[0], 16), row[2]) not in renamed:
                kept.append(line)
        ledger.write_text("".join(kept))
    print(f"Updated {path.relative_to(ROOT)} and {CONFIG.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
