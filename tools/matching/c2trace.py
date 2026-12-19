#!/usr/bin/env python3
"""Show the compiler's own decisions for one function of our build: registers, stack slots, operand order.

    python3 tools/matching/c2trace.py registers src/legogame/shop.cpp DrawSubItems
    python3 tools/matching/c2trace.py registers src/legogame/shop.cpp DrawSubItems --compare item_scale normal_push
    python3 tools/matching/c2trace.py slots src/batman.cpp NuMain
    python3 tools/matching/c2trace.py operands src/legogame/chris.cpp ProcessStarFighter

The unit is compiled with the build's flags (as whyline.py does, plus a /FAsc listing) by a scratch copy
of the compiler in build/c2trace/ that runs under gdb (`apt-get install gdb`). The copy's c2.dll differs
from the pinned one in one byte (an int3 at the start of each function's back end); its hash is checked
against config/toolchain.json first. The function is a C name, linker name or 0xVA.

registers: the global register allocator. One row per candidate in allocation order (priority, then the
  tie field, then the later candidate number): source name (parameter, local, global, static; a constant
  or address by its value; a compiler temporary by the tree that defines it, else `temporary #id`), the
  priority, uses, benefit (the candidate is coloured only if it is above 0), the allowed registers when
  not all are, and the register it got or what happened to it. The allocator runs several passes (float
  values have their own, gf0.. are the float pseudo registers); every pass is shown. Candidates left in
  memory before ordering (SpillObvious) are counted, and listed with --all. The priority is the sum over basic blocks of
  `cost x pressure x weight` where the candidate is referenced (cost 2 per reference, a definition counts
  like a use) minus `pressure x weight` for each block it lives through unused.
  --compare A B: the blocks where A or B add or lose points, side by side with the running difference;
  A and B are source names or candidate numbers (`#3c`); a name with several lifetimes must be given by
  number, and --pass N picks the pass (default: the first that has both). Blocks are named by the source
  lines of their instructions, the compiler's own line numbers counted from the function's first line
  (read from the listing); lines of code inlined from another function are not checked and may be off.
  --scratch: the integer scratch temporaries in the order they got a register (`turn`: the rotation
  through EAX, ECX and EDX; `hint`: a preferred register, no turn).
slots: every stack value as the slot sort sees it (ColorStackElements): position in the sorted list
  (size ascending, then reference count descending), reference count, size, and address-taken values
  (which overlap everything); with our offsets from the listing (`_name$`, `tvNNN`), grouped by slot.
operands: every comparison of the operand sort (OptCmpHashVal) of commutative operations: the two trees,
  their keys, and which is placed first (the larger key; equal keys keep their order). Phases are
  printed as they start; the last phase decides the code. Each distinct comparison is listed once per
  phase; comparisons against a constant (key below 0x10000, always last) only with --constants. The
  symbol numbers that the keys use are listed once at the top. The sort has no source lines: find the
  expression by its operands.
"""
import argparse
from collections import OrderedDict
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import time

if __package__:
    from . import whyline
    from ..cc import environment
    from ..lib import ROOT, load_symbols, sha256, toolchain_pin
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from tools.matching import whyline
    from tools.cc import environment
    from tools.lib import ROOT, load_symbols, sha256, toolchain_pin

OUT = ROOT / "build/c2trace"
GDB_SCRIPT = Path(__file__).with_name("c2trace_gdb.py")
# Entry of dop2_GetInitialTuples in c2.dll (file offset = RVA): `push ecx`, replaced by int3.
PATCH_OFFSET, PATCH_OLD, PATCH_NEW = 0x106670, b"\x51", b"\xcc"
WINE_LOADERS = ("/usr/lib/wine/wine", "/usr/lib/i386-linux-gnu/wine/wine", "/opt/wine-stable/bin/wine",
                "/usr/lib/wine/i386-unix/wine")
KINDS = {3: "temporary", 4: "local", 5: "parameter", 7: "global", 8: "static", 13: "constant"}
ALL_INTEGER = {"eax", "ecx", "edx", "ebx", "ebp", "esi", "edi"}


class TraceError(Exception):
    pass


# ---- running the compiler under gdb

def wine_loader(wine):
    """The 32-bit ELF Wine loader that gdb can start (the `wine` command is often a shell script)."""
    for candidate in (os.path.realpath(wine), *WINE_LOADERS):
        try:
            with open(candidate, "rb") as stream:
                header = stream.read(5)
        except OSError:
            continue
        if header[:4] == b"\x7fELF" and header[4] == 1:
            return candidate
    raise TraceError("no 32-bit Wine loader found (looked for " + ", ".join(WINE_LOADERS) + ")")


def scratch_compiler(compiler):
    """A copy of the pinned compiler's bin/ under build/c2trace/ with the patched c2.dll."""
    pin, _ = toolchain_pin(ROOT)
    expected = pin["files"]["c2.dll"]
    if sha256(compiler / "c2.dll") != expected:
        raise TraceError(f"{compiler / 'c2.dll'} is not the pinned c2.dll (sha256 {expected}); run make setup")
    target = OUT / "bin"
    for path in compiler.rglob("*"):
        copy = target / path.relative_to(compiler)
        if path.is_dir() or path.name == "c2.dll":
            continue
        if not copy.is_file() or copy.stat().st_size != path.stat().st_size:
            copy.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, copy)
    data = bytearray((compiler / "c2.dll").read_bytes())
    if data[PATCH_OFFSET:PATCH_OFFSET + len(PATCH_OLD)] != PATCH_OLD:
        raise TraceError("c2.dll has unexpected bytes at the patch site")
    data[PATCH_OFFSET:PATCH_OFFSET + len(PATCH_NEW)] = PATCH_NEW
    patched = target / "c2.dll"
    if not patched.is_file() or patched.read_bytes() != data:
        patched.write_bytes(data)
    return target


def trace(view, unit, symbol):
    """Compile `unit` under gdb; return (events, listing text)."""
    if shutil.which("gdb") is None:
        raise TraceError("gdb is required (apt-get install gdb)")
    try:
        compiler, wine, env = environment()
    except ValueError as error:
        raise TraceError(str(error))
    loader = wine_loader(wine)
    bin_dir = scratch_compiler(compiler)
    stem = OUT / Path(unit).stem
    obj, listing, events = stem.with_suffix(".obj"), stem.with_suffix(".cod"), stem.with_suffix(f".{view}.json")
    for path in (obj, listing, events):
        path.unlink(missing_ok=True)
    env = dict(env, C2TRACE_OUT=str(events), C2TRACE_FUNCTION=symbol, C2TRACE_VIEW=view)
    command = ["gdb", "-q", "-batch", "-nx", "-x", str(GDB_SCRIPT), "--args", loader,
               *whyline.listing_command(bin_dir, unit, obj, listing)]
    result = subprocess.run(command, cwd=ROOT, env=env, capture_output=True, text=True, errors="replace",
                            timeout=900)
    lines = events.read_text().splitlines() if events.is_file() else []
    if not obj.is_file() or not obj.stat().st_size or not lines or json.loads(lines[-1])["e"] != "end":
        raise TraceError("the traced compile failed:\n" + (result.stdout + result.stderr)[-3000:])
    parsed = [json.loads(line) for line in lines]
    errors = [event for event in parsed if event["e"] == "error"]
    if errors:
        print(f"c2trace: {len(errors)} events could not be read; the trace may be incomplete", file=sys.stderr)
    return parsed, listing.read_text(errors="replace")


# ---- reading the events

def plain(name):
    """A C name without the leading underscore of its decorated form."""
    return name[1:] if name.startswith("_") and not name.startswith("__") else name


def describe(sym):
    """Readable name of a symbol record from the trace."""
    kind = sym.get("kind")
    if kind == 13:
        value = sym.get("value", "?")
        return "&" + plain(value[1:]) if value.startswith("&") else "const " + value
    if kind == 4 and not sym.get("name"):
        return f"unnamed local #{sym['id']:x}"
    if kind == 3:
        return f"temporary #{sym['id']:x}" + (f" = {sym['value']}" if sym.get("value") else "")
    name = sym.get("name")
    real = re.fullmatch(r"__real@([0-9a-f]{8}|[0-9a-f]{16})", name or "")
    if real:
        digits = real.group(1)
        value = struct.unpack("<f" if len(digits) == 8 else "<d", bytes.fromhex(digits)[::-1])[0]
        return f"{value!r}f" if len(digits) == 8 else repr(value)
    if name:
        return plain(name)
    return f"{KINDS.get(kind, f'kind {kind}')} #{sym['id']:x}"


def function_base(listing, symbol):
    """The function's first source line in the listing; the compiler's line numbers count from it (1)."""
    entries = whyline.parse_listing(listing, symbol)
    return entries[0][2][0] if entries else 0


def split_passes(events):
    """Allocation passes of the trace: [{"blocks": [...], "candidates": OrderedDict num -> row}].

    A pass is one run of Spillcosts (block events), InsertInList (insert) and ChoosePhysReg (choose).
    A note about a candidate that is not on the current list (SpillObvious before ordering, mostly)
    belongs to the next pass."""
    passes, current, state, pending = [], None, None, []

    def start():
        nonlocal current
        current = {"blocks": [], "candidates": OrderedDict()}
        passes.append(current)
        for note in pending:
            attach(note)
        pending.clear()

    def attach(note):
        rows = current["candidates"]
        if note["num"] not in rows:
            rows[note["num"]] = {"num": note["num"], "sym": note["sym"], "notes": [], "listed": False,
                                 **{k: note[k] for k in ("priority", "uses", "benefit")}}
        rows[note["num"]]["notes"].append(note["what"])

    for event in events:
        kind = event["e"]
        if kind == "block":
            if current is None or state in ("insert", "choose"):
                start()
            current["blocks"].append({"pressure": event["pressure"], "weight": event["weight"],
                                      "lines": event["lines"], "values": {}, "refs": set()})
            state = "block"
        elif kind in ("cost", "idle") and current is not None and current["blocks"]:
            block = current["blocks"][-1]
            value = event["value"] if kind == "cost" else -event["value"]
            block["values"][event["num"]] = block["values"].get(event["num"], 0) + value
            if kind == "cost":
                block["refs"].add(event["num"])
        elif kind == "insert":
            if current is None or state == "choose":
                start()
            current["candidates"][event["num"]] = {
                "num": event["num"], "sym": event["sym"], "notes": [], "listed": True, "allowed": event["allowed"],
                **{k: event[k] for k in ("priority", "tie", "uses", "benefit")}}
            state = "insert"
        elif kind == "choose" and current is not None and event["num"] in current["candidates"]:
            current["candidates"][event["num"]].update(reg=event["reg"], prefs=event["prefs"])
            state = "choose"
        elif kind == "note":
            if current is not None and state in ("insert", "choose") and event["num"] in current["candidates"]:
                attach(event)
            else:
                pending.append(event)
    if pending:
        start()
    for entry in passes:
        for row in entry["candidates"].values():
            row["blocks"] = {index: block["values"][row["num"]] for index, block in enumerate(entry["blocks"])
                             if row["num"] in block["values"]}
            row["lines"] = [line for block in entry["blocks"] if row["num"] in block["refs"]
                            for line in block["lines"]]
    return [entry for entry in passes if entry["candidates"]]


def allocation_order(rows):
    """Candidates on the priority list in the order InsertInList keeps them, then the others."""
    listed = [r for r in rows if r["listed"]]
    listed.sort(key=lambda r: (-r["priority"], -r["tie"], -r["num"]))
    return listed + [r for r in rows if not r["listed"]]


def outcome(row):
    if row.get("reg"):
        return row["reg"]
    if "memory" in row["notes"] or not row["listed"]:
        return "memory"
    return "none"


def why(row):
    parts = [note for note in row["notes"] if note != "memory"]
    allowed = row.get("allowed")
    if allowed and set(allowed) != ALL_INTEGER and not all(r.startswith("gf") for r in allowed):
        parts.append("allowed " + " ".join(allowed))
    prefs = row.get("prefs") or {}
    if prefs:
        parts.append("preference " + " ".join(f"{reg}{weight:+d}" for reg, weight in prefs.items()))
    return "; ".join(parts)


def line_text(lines, base, most=None):
    """Absolute line numbers as a compact range list, with at most `most` ranges."""
    absolute = sorted({base + line - 1 for line in lines}) if base else sorted(set(lines))
    ranges, start, last = [], None, None
    for line in absolute:
        if start is None:
            start = last = line
        elif line == last + 1:
            last = line
        else:
            ranges.append((start, last))
            start = last = line
    if start is not None:
        ranges.append((start, last))
    text = ",".join(str(a) if a == b else f"{a}-{b}" for a, b in ranges[:most])
    if most is not None and len(ranges) > most:
        text += f",... {ranges[-1][1]}"
    return text or "-"


def table(rows, headers, out):
    """Print aligned columns; numbers are right-aligned, a None row is an empty line between groups."""
    body = [r for r in rows if r is not None]
    widths = [max([len(str(h))] + [len(str(r[i])) for r in body]) for i, h in enumerate(headers)]
    for values in [headers, *rows]:
        if values is None:
            print(file=out)
            continue
        cells = [str(v).rjust(w) if isinstance(v, int) and values is not headers else str(v).ljust(w)
                 for v, w in zip(values, widths)]
        print("  " + "  ".join(cells).rstrip(), file=out)


def row_name(row, base):
    if not row["sym"]:
        return f"#{row['num']:x}"
    name = describe(row["sym"])
    if row["sym"]["kind"] == 3 and not row["sym"].get("value") and row.get("lines"):
        name += f" (line {line_text(row['lines'], base, most=3)})"
    return name


def print_registers(passes, base, out=sys.stdout, everything=False):
    for number, entry in enumerate(passes, 1):
        rows = allocation_order(list(entry["candidates"].values()))
        floats = any(str(r.get("reg", "")).startswith("gf") or any(a.startswith("gf") for a in r.get("allowed", []))
                     for r in rows)
        shown = [r for r in rows if everything or r["listed"]]
        listed = sum(r["listed"] for r in rows)
        if not shown:
            continue
        print(f"pass {number}{' (float)' if floats else ''}: {len(entry['blocks'])} blocks, {listed} candidates on "
              f"the list, {len(rows) - listed} left in memory before ordering"
              + ("" if everything or len(rows) == listed else " (--all lists them)"), file=out)
        table([(row_name(r, base), f"#{r['num']:x}", r.get("priority", "") if r["listed"] else "",
                r.get("uses", ""), r.get("benefit", ""), r.get("tie", "") if r["listed"] else "", outcome(r), why(r))
               for r in shown], ("name", "cand", "priority", "uses", "benefit", "tie", "register", "why"), out)
        print(file=out)
    print("  order: priority, then tie (larger first), then the later candidate; none: no register in this pass\n"
          "  (the allocator repeats with split or rewritten candidates); memory: spilled; lines: source lines of\n"
          "  the blocks where a temporary is referenced", file=out)


def print_scratch(events, base, out=sys.stdout):
    """The integer scratch temporaries in the order RegAssign gave them a register."""
    rows = [(line_text([e["line"]], base) if e["line"] else "-", f"#{e['id']:x}", e["how"], e["reg"])
            for e in events if e["e"] == "scratch" and not e["reg"].startswith("gf")]
    print("scratch temporaries (turn: the EAX, ECX, EDX rotation; hint: a preferred register, no turn):", file=out)
    table(rows, ("line", "temporary", "how", "register"), out)


def find_candidate(passes, name):
    """[(pass index, row)] of the candidates `name` (source name or #num) denotes."""
    found = []
    for index, entry in enumerate(passes):
        for row in entry["candidates"].values():
            if name.startswith("#"):
                hit = row["num"] == int(name[1:], 16)
            else:
                hit = row["sym"] is not None and describe(row["sym"]) == name
            if hit and row["listed"]:
                found.append((index, row))
    return found


def compare(passes, base, first, second, pass_number=None, out=sys.stdout):
    """Per-block contributions of two candidates of one pass, side by side."""
    picked = {}
    for name in (first, second):
        found = find_candidate(passes, name)
        if pass_number is not None:
            found = [(i, r) for i, r in found if i == pass_number - 1]
        if not found:
            raise TraceError(f"{name}: no candidate of that name" + (f" in pass {pass_number}" if pass_number else ""))
        picked[name] = found
    shared = sorted({i for i, _ in picked[first]} & {i for i, _ in picked[second]})
    if not shared:
        raise TraceError(f"{first} and {second} are in no common pass")
    index = shared[0]
    rows = []
    for name in (first, second):
        here = [r for i, r in picked[name] if i == index]
        if len(here) > 1:
            raise TraceError(f"{name} has {len(here)} candidates (lifetimes) in pass {index + 1}: "
                             + " ".join(f"#{r['num']:x}" for r in here) + "; name one")
        rows.append(here[0])
    a, b = rows
    blocks = passes[index]["blocks"]
    print(f"pass {index + 1}: A = {row_name(a, base)} (#{a['num']:x}) priority {a['priority']} -> {outcome(a)}; "
          f"B = {row_name(b, base)} (#{b['num']:x}) priority {b['priority']} -> {outcome(b)}; "
          f"A - B = {a['priority'] - b['priority']}", file=out)
    table_rows, running = [], 0
    for number, block in enumerate(blocks):
        if number not in a["blocks"] and number not in b["blocks"]:
            continue
        va, vb = a["blocks"].get(number), b["blocks"].get(number)
        if not va and not vb:
            continue
        running += (va or 0) - (vb or 0)

        def cell(value, row):
            if value is None:
                return "."
            return f"{value:+d}" if row["num"] in block["refs"] else f"live {value:+d}"
        table_rows.append((number, line_text(block["lines"], base), block["pressure"], block["weight"],
                           2 * block["pressure"] * block["weight"], cell(va, a), cell(vb, b),
                           f"{(va or 0) - (vb or 0):+d}", f"{running:+d}"))
    table(table_rows, ("block", "lines", "pressure", "weight", "ref=2pw", "A", "B", "A-B", "running"), out)
    print("  A, B: cost x pressure x weight where referenced (cost 2 per reference), live: -pressure x weight\n"
          "  where it lives through unused, .: neither; blocks where both add 0 are left out", file=out)


# ---- slots

LISTING_SLOT = re.compile(r"^(\S+)\s*=\s*(-?\d+)\s*;\s*size\s*=\s*(\d+)")


def listing_slots(text, symbol):
    """[(name, offset, size)] of the `_name$ = offset ; size = n` table in front of `symbol`'s PROC."""
    table_, result = [], None
    for line in text.splitlines():
        if line.startswith(symbol + "\tPROC") or line.startswith(symbol + " PROC"):
            result = table_
            break
        found = LISTING_SLOT.match(line)
        if found:
            table_.append((found.group(1), int(found.group(2)), int(found.group(3))))
        elif not line.startswith(";") and line.strip() and "SEGMENT" not in line:
            table_ = []
    return result or []


def slot_key(name):
    """Listing name -> key shared with the trace: ('tv', id) for temporaries, else the source name."""
    if re.fullmatch(r"tv\d+", name):
        return ("tv", int(name[2:]))
    return ("name", name.split("$")[0])


def print_slots(events, listing, symbol, out=sys.stdout):
    lists = [event["list"] for event in events if event["e"] == "elements"]
    elements = lists[-1] if lists else []
    slots = listing_slots(listing, symbol)
    order = {}
    for position, element in enumerate(elements, 1):
        key = ("tv", element["id"]) if element["kind"] == 3 else ("name", element["name"] or "")
        order.setdefault(key, (position, element))
    rows, seen = [], set()
    for name, offset, size in slots:
        key = slot_key(name)
        position, element = order.get(key, (None, None))
        if element is not None:
            seen.add(key)
        rows.append((offset, name, size, element, position))
    for key, (position, element) in order.items():
        if key not in seen:
            name = f"tv{element['id']}" if element["kind"] == 3 else (element["name"] or "?") + "$"
            rows.append((None, name, element["size"], element, position))
    rows.sort(key=lambda r: (r[0] is None, r[0] if r[0] is not None else 0, r[4] or 0))
    if len(lists) > 1:
        print(f"the slot sort ran {len(lists)} times for this function; the last run is shown", file=out)
    printed, last = [], None
    for offset, name, size, element, position in rows:
        if printed and offset != last:
            printed.append(None)
        last = offset
        label = plain(name).rstrip("$")
        printed.append(("-" if offset is None else f"{offset:+d}", label, size,
                        KINDS.get(element["kind"], "?") if element else "", element["count"] if element else "",
                        position or "", "address taken" if element and element["address_taken"] else ""))
    if not printed:
        print("  no stack values (everything in registers)", file=out)
        return
    table(printed, ("offset", "name", "size", "kind", "refs", "order", "note"), out)
    print("  order: position in the slot sort's list (size ascending, then refs descending); refs: operand\n"
          "  count the sort uses; offset from the listing (negative: locals, positive: parameter homes; -: no\n"
          "  slot in the listing); rows with one offset share a slot", file=out)


# ---- operands

def print_operands(events, out=sys.stdout, constants=False):
    symbols = OrderedDict()
    for event in events:
        if event["e"] == "compare":
            for kind, number, name in event["syms"]:
                symbols.setdefault((kind, number), name)
    if symbols:
        print("symbol numbers (a plain variable's key is 0x10000 | number << 5; a temporary is listed with the\n"
              "tree that defines it, where it has one):", file=out)
        rows = [(KINDS.get(kind, kind), f"#{number:x}",
                 "= " + name if kind == 3 else describe({"kind": kind, "id": number, "name": name}))
                for (kind, number), name in sorted(symbols.items(), key=lambda item: (item[0][0] == 3, item[0][1]))]
        table(rows, ("kind", "number", "name"), out)
        print(file=out)
    phases, phase, hidden = OrderedDict(), "start", {}
    for event in events:
        if event["e"] == "phase":
            phase = event["name"]
        elif event["e"] == "compare":
            a, ka, b, kb = event["a"], event["ka"], event["b"], event["kb"]
            if kb > ka:
                a, ka, b, kb = b, kb, a, ka
            pairs = phases.setdefault(phase, OrderedDict())
            if kb < 0x10000 and not constants:
                hidden[phase] = hidden.get(phase, 0) + 1
                continue
            pairs[(a, ka, b, kb)] = pairs.get((a, ka, b, kb), 0) + 1
    for number, (phase, pairs) in enumerate(phases.items(), 1):
        last = " (decides the code)" if number == len(phases) else ""
        skipped = f", {hidden[phase]} against a constant not shown (--constants)" if hidden.get(phase) else ""
        print(f"phase: {phase}{last}, {sum(pairs.values())} comparisons{skipped}", file=out)
        rows = [(a, f"{ka:#x}", "=" if ka == kb else ">", b, f"{kb:#x}", f"x{count}" if count > 1 else "")
                for (a, ka, b, kb), count in pairs.items()]
        table(rows, ("first", "key", "", "second", "key", "seen"), out)
        print(file=out)
    print("  first: the operand evaluated first (the larger key); =: equal keys, the written order stays;\n"
          "  tmp#N: a temporary or optimiser table entry; cvt: the conversion around a float operand", file=out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("view", choices=("registers", "slots", "operands"))
    parser.add_argument("unit", help="source file of the function, e.g. src/legogame/shop.cpp")
    parser.add_argument("function", help="C name, linker name or original VA (0x...)")
    parser.add_argument("--compare", nargs=2, metavar=("A", "B"), help="registers: two candidates block by block")
    parser.add_argument("--pass", dest="pass_number", type=int, help="registers: the pass for --compare")
    parser.add_argument("--scratch", action="store_true", help="registers: also the scratch temporaries")
    parser.add_argument("--constants", action="store_true",
                        help="operands: also comparisons against a constant (which always goes last)")
    parser.add_argument("--all", action="store_true",
                        help="registers: also candidates left in memory before ordering")
    args = parser.parse_args()
    if not (ROOT / args.unit).is_file():
        parser.error(f"{args.unit}: no such source file")
    try:
        symbol = whyline.find_record(args.function, load_symbols())["symbol"]
    except ValueError:
        symbol = args.function if args.function.startswith(("_", "?", "@")) else "_" + args.function
    began = time.time()
    try:
        events, listing = trace(args.view, args.unit, symbol)
        if not any(event["e"] == "function" for event in events):
            raise TraceError(f"{symbol} was not compiled in {args.unit} (not defined there, or inlined)")
        print(f"{symbol} in {args.unit}")
        if args.view == "registers":
            passes = split_passes(events)
            base = function_base(listing, symbol)
            if args.compare:
                compare(passes, base, *args.compare, pass_number=args.pass_number)
            else:
                print_registers(passes, base, everything=args.all)
                if args.scratch:
                    print_scratch(events, base)
        elif args.view == "slots":
            print_slots(events, listing, symbol)
        else:
            print_operands(events, constants=args.constants)
    except TraceError as error:
        print(f"c2trace: {error}", file=sys.stderr)
        return 1
    print(f"({time.time() - began:.1f} s)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
