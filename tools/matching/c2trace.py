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

registers: the global register allocator. The allocator runs per register class (float values first,
  gf0.. are the float pseudo registers, then integer); each class has a first allocation and, when
  candidates were split, retry passes over the same list for the pieces. Every pass is printed with its
  kind and the line range of its blocks. One row per candidate in allocation order (priority, then the
  tie field, then the later candidate number): source name (parameter, local, global, static; a constant
  or address by its value; a compiler temporary by the tree that defines it, else `temporary #id`), the
  priority, uses, benefit (the candidate is coloured only if it is above 0), the register it got, and
  why not: benefit not above 0, deferred or put back on the list, spilled, split into pieces, no register
  left, and which candidates took the registers it could have had (`lost esi to index`). Each constant's
  benefit is broken down by use: line, whether the instruction has a memory operand the constant can
  replace, block weight, and the load subtracted. A table lists every constant that got a register.
  Candidates left in memory before ordering (SpillObvious) are counted, and listed with --all. The
  priority is the sum over basic blocks of `cost x pressure x weight` where the candidate is referenced
  (cost 2 per reference, a definition counts like a use) minus `pressure x weight` for each block it
  lives through unused.
  --compare A B: the blocks where A or B add or lose points, side by side with the running difference
  (--all-blocks: also blocks where both score 0); A and B are source names or candidate numbers (`#3c`);
  a name with several lifetimes must be given by number, and --pass N picks the pass (default: the first
  that has both). Blocks are named by the source lines of their instructions, the compiler's line
  numbers counted from the function's opening brace; lines of code inlined from another function are
  not checked and may be off.
  --scratch: the integer scratch temporaries in code order: line, what the temporary holds, and its turn
  in the rotation through EAX, ECX and EDX (`hint`: a preferred register, no turn).
slots: the stack slot colouring (colorElemental), value by value in the order it runs: the value, its
  source lines, size, reference count, the slots it tried and why each refused it (too large, or a
  lifetime overlap with a named user), and the slot it joined or the new slot it opened; then the sorted
  list (size ascending, then reference count descending) with the permutation of slot numbers, and our
  offsets from the listing (`_name$`, `tvNNN`; block locals keep their `$NNN` suffix), grouped by slot.
  --retail: retail's stack operands of the same function (res/orig/LEGOStarWarsSaga.exe, capstone) by
  offset next to ours, normalised to our frame base, with access counts; marks offsets with no
  counterpart and counts or sizes that differ. Retail esp is tracked linearly: pushes, sub/add esp,
  calls (cdecl unless the name says the callee pops), and per jump target; an aligned frame (`and esp`)
  restarts the count and skips ebp operands. Code that branches with different depths, or a callee that
  pops without saying so, makes offsets after it unreliable; the check line says how many named
  operands land on their slot.
operands: every comparison of the operand sort (OptCmpHashVal) of commutative operations: the source
  line, the two trees, their keys, and which is placed first (the larger key; equal keys keep their
  order). Phases are printed as they start; the last phase decides the code. Each distinct comparison is
  listed once per phase; comparisons against a constant (key below 0x10000, always last) only with
  --constants. All symbols are numbered at the top (parameters, locals, globals; numbers follow the
  first reference), and the temporaries of the last phase's table with the expression they stand for
  and the first line that uses them.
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
    from . import fingerprint, whyline
    from ..cc import environment
    from ..lib import ROOT, load_symbols, sha256, toolchain_pin
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from tools.matching import fingerprint, whyline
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


def function_base(listing, symbol, source=None):
    """The source line the compiler counts as 1: the line of the function's opening brace.

    The listing's first line is that of the first instruction, which can lie further down (a function
    without a prologue starts with its first statement); from there the source is searched backwards
    for the function's name and forwards from the name for the brace."""
    entries = whyline.parse_listing(listing, symbol)
    if not entries:
        return 0
    first = entries[0][2][0]
    name = whyline.display_name(symbol)
    if not source or not name:
        return first
    lines = source.splitlines()
    pattern = re.compile(r"(^|[^\w])" + re.escape(name) + r"\s*\(")
    for start in range(min(first, len(lines)), 0, -1):
        if pattern.search(lines[start - 1]):
            for line in range(start, first + 1):
                if "{" in lines[line - 1]:
                    return line
            break
    return first


def round_rows(events):
    """Allocation rounds of the trace: [{"blocks", "candidates", "cls", "kind", "of", "benefit"}].

    Color allocates each register class with one priority list. A class starts with a `first` round
    (Spillcosts, SpillObvious, the list); when a candidate is split, a `split` round costs the pieces
    and inserts them into the same list, and colouring goes on. So a choice or note during a split round
    can belong to a candidate of an earlier round of the class: rows are found by number within the
    class. A note before the round's list exists (SpillObvious) is a row of the round, not on the list."""
    passes, current, members, chosen, state = [], None, {}, None, "costing"

    def start(kind="first", cls=None):
        nonlocal current, members, state
        if kind == "first":
            members = {}
        current = {"blocks": [], "candidates": OrderedDict(), "cls": cls, "kind": kind, "benefit": {},
                   "of": passes[-1]["of"] if kind == "split" and passes else len(passes) + 1}
        passes.append(current)
        state = "costing"

    for event in events:
        kind = event["e"]
        if kind == "round":
            start(event["kind"], event["cls"])
            continue
        if current is None:
            if kind not in ("block", "insert", "note", "benefit"):
                continue
            start()
        if kind == "block":
            current["blocks"].append({"pressure": event["pressure"], "weight": event["weight"],
                                      "lines": event["lines"], "values": {}, "refs": set()})
        elif kind in ("cost", "idle") and current["blocks"]:
            block = current["blocks"][-1]
            value = event["value"] if kind == "cost" else -event["value"]
            block["values"][event["num"]] = block["values"].get(event["num"], 0) + value
            if kind == "cost":
                block["refs"].add(event["num"])
        elif kind == "benefit":
            current["benefit"].setdefault(event["num"], []).append(event)
        elif kind == "insert":
            row = members.get(event["num"])
            if state == "colouring" and row is not None and row["listed"]:
                row["notes"].append("put back on the list (better to defer)")
                continue
            state = "listed"
            fields = {"num": event["num"], "sym": event["sym"], "listed": True, "allowed": event["allowed"],
                      **{k: event[k] for k in ("priority", "tie", "uses", "benefit")}}
            row = current["candidates"].get(event["num"])
            if row is None:
                row = current["candidates"][event["num"]] = {"notes": [], "taken": [], **fields}
            else:
                row.update(fields)
            members[event["num"]] = row
        elif kind == "choose":
            state = "colouring"
            row = members.get(event["num"])
            if row is not None:
                row.update(reg=event["reg"], prefs=event["prefs"])
                chosen = row
        elif kind == "cut":
            row = members.get(event["num"])
            if row is not None and chosen is not None:
                row["notes"].append(f"split around {short_name(chosen)}")
        elif kind == "taken":
            row = members.get(event["num"])
            if row is not None and chosen is not None:
                row["taken"].append((event["reg"], chosen))
        elif kind == "note":
            row = members.get(event["num"]) if state != "costing" else None
            if state != "costing":
                state = "colouring"
            if row is None:
                row = current["candidates"].get(event["num"])
            if row is None:
                row = current["candidates"][event["num"]] = {
                    "num": event["num"], "sym": event["sym"], "notes": [], "listed": False, "taken": [],
                    **{k: event[k] for k in ("priority", "uses", "benefit")}}
            row["notes"].append(event["what"])
    for entry in passes:
        for row in entry["candidates"].values():
            row["blocks"] = {index: block["values"][row["num"]] for index, block in enumerate(entry["blocks"])
                             if row["num"] in block["values"]}
            row["lines"] = [line for block in entry["blocks"] if row["num"] in block["refs"]
                            for line in block["lines"]]
            row["parts"] = entry["benefit"].get(row["num"], [])
    return passes


def split_passes(events):
    """The rounds that have candidates, numbered from 1 as printed."""
    passes = [entry for entry in round_rows(events) if entry["candidates"]]
    numbers = {id(entry): number for number, entry in enumerate(passes, 1)}
    first = {}
    for entry in passes:
        entry["number"] = numbers[id(entry)]
        if entry["kind"] == "first":
            first[entry["of"]] = entry
        head = first.get(entry["of"], entry)
        entry["first"], entry["float"] = head["number"], is_float(head)
    return passes


def allocation_order(rows):
    """Candidates on the priority list in the order InsertInList keeps them, then the others."""
    listed = [r for r in rows if r["listed"]]
    listed.sort(key=lambda r: (-r["priority"], -r["tie"], -r["num"]))
    return listed + [r for r in rows if not r["listed"]]


SPLIT_NOTES = ("no register: split", "no register: split into single-block pieces", "no register left: split")


def outcome(row):
    if row.get("reg"):
        return row["reg"]
    if "memory" in row["notes"] or not row["listed"]:
        return "memory"
    if any(note in SPLIT_NOTES or note.startswith("split around") for note in row["notes"]):
        return "split"
    return "none"


def is_float(entry):
    return any(str(r.get("reg", "")).startswith("gf") or any(a.startswith("gf") for a in r.get("allowed", []))
               for r in entry["candidates"].values())


SUBSTITUTION = "one definition, one use: substitution tried"


def short_name(row):
    """A candidate in a reason: its source name, or #num for a temporary."""
    if not row["sym"] or row["sym"]["kind"] == 3:
        return f"#{row['num']:x}"
    return describe(row["sym"])


def notes_text(row):
    """The allocator's notes, each once (with a count), in the order they came."""
    counts, emptied = OrderedDict(), "no register left: split" in row["notes"]
    for note in row["notes"]:
        if note == "memory" or emptied and note.startswith("split around"):
            continue
        if note == "no register left: split" and row.get("taken"):
            reg, holder = row["taken"][-1]
            note = f"no register left ({reg}, the last, went to {short_name(holder)}): split"
        if note == SUBSTITUTION:
            note = "one definition, one use: not substituted" if row["listed"] else \
                "one definition, one use: substituted"
        counts[note] = counts.get(note, 0) + 1
    return [note + (f" (x{count})" if count > 1 else "") for note, count in counts.items()]


def why(row, base=0, most=3):
    parts = notes_text(row)
    allowed = row.get("allowed")
    if allowed and set(allowed) != ALL_INTEGER and not all(r.startswith("gf") for r in allowed):
        parts.append("allowed " + " ".join(allowed))
    if not row.get("reg") and row.get("taken"):
        lost = [f"{reg} to {short_name(holder)}" for reg, holder in row["taken"]]
        parts.append("lost " + ", ".join(lost[:most]) + (f" and {len(lost) - most} more" if len(lost) > most else ""))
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


def span_text(lines, base):
    """First to last absolute line of a set of compiler line numbers."""
    lines = [line for line in lines if line]
    if not lines:
        return "-"
    low, high = base + min(lines) - 1 if base else min(lines), base + max(lines) - 1 if base else max(lines)
    return str(low) if low == high else f"{low}-{high}"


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


def pass_title(entry, base, listed, unlisted, everything):
    kind = "float" if entry.get("float", is_float(entry)) else "integer"
    if entry["kind"] == "first":
        what = f"{kind} class {entry['cls']}, first allocation" if entry["cls"] is not None else kind
    else:
        what = f"{kind} class {entry['cls']}, retry after splitting (same list as pass {entry['first']})"
    lines = [line for block in entry["blocks"] for line in block["lines"]]
    return (f"pass {entry['number']} ({what}): {len(entry['blocks'])} blocks, lines {span_text(lines, base)}, "
            f"{listed} candidates on the list, {unlisted} left in memory before ordering"
            + ("" if everything or not unlisted else " (--all lists them)"))


def benefit_text(row, base, most=6):
    """The parts of a constant's benefit: each use adds cost x weight (1 where the instruction has a memory
    operand the constant can replace, 0 where an immediate is as good), the load of the constant into its
    register subtracts the weight. Uses that add 0 are only counted."""
    groups, zero, total = OrderedDict(), {"memory": 0, "register": 0}, 0
    for part in row["parts"]:
        total += part["value"]
        where = base + part["line"] - 1 if base and part["line"] else part["line"]
        if part["what"] in ("load", "store"):
            key = ("load", part["value"], part["weight"])
        elif part["value"] == 0:
            zero["memory" if part["memory"] else "register"] += 1
            continue
        else:
            key = ("memory" if part["memory"] else "register", part["value"], part["weight"])
        groups.setdefault(key, []).append(where)
    pieces = []
    for (what, value, weight), lines in groups.items():
        listed = ",".join(str(line) for line in lines[:most]) + (",..." if len(lines) > most else "")
        pieces.append(f"{value:+d}" + (f" x{len(lines)}" if len(lines) > 1 else "")
                      + f" ({what}{f' w{weight}' if weight != 1 else ''}: {listed})")
    if zero["memory"] or zero["register"]:
        pieces.append(f"0 x{zero['memory'] + zero['register']} ({zero['register']} register, "
                      f"{zero['memory']} memory operand)")
    rest = row.get("benefit", total) - total
    return f"benefit {row.get('benefit', total)} = " + " ".join(pieces) + (f" {rest:+d} counted elsewhere" if rest else "")


def print_registers(passes, base, out=sys.stdout, everything=False):
    for entry in passes:
        rows = allocation_order(list(entry["candidates"].values()))
        shown = [r for r in rows if everything or r["listed"]]
        listed = sum(r["listed"] for r in rows)
        print(pass_title(entry, base, listed, len(rows) - listed, everything), file=out)
        if not shown:
            print(file=out)
            continue
        table([(row_name(r, base), f"#{r['num']:x}", r.get("priority", "") if r["listed"] else "",
                r.get("uses", ""), r.get("benefit", ""), r.get("tie", "") if r["listed"] else "", outcome(r),
                why(r, base))
               for r in shown], ("name", "cand", "priority", "uses", "benefit", "tie", "register", "why"), out)
        constants = [r for r in shown if r["sym"] and r["sym"]["kind"] == 13 and r["parts"]]
        if constants:
            print("  benefit of the constants: +cost x weight per use (cost 1 where the instruction has a memory\n"
                  "  operand, 0 where an immediate is as good), -weight for the load; w: block weight:", file=out)
            for row in constants:
                print(f"    {row_name(row, base)} #{row['num']:x}: {benefit_text(row, base)}", file=out)
        print(file=out)
    print("  order: priority, then tie (larger first), then the later candidate. register: none: no register\n"
          "  (why: the notes of the allocator; lost REG to X: X took that register while this one waited),\n"
          "  split: cut into pieces that come back in a retry pass, memory: spilled. A class's retry passes\n"
          "  continue its list; lines: source lines of the blocks where a temporary is referenced", file=out)


def print_scratch(events, base, out=sys.stdout):
    """The integer scratch temporaries in code order, with the rotation turn each one took."""
    rows, turn = [], 0
    for index, event in enumerate(e for e in events if e["e"] == "scratch" and not e["reg"].startswith("gf")):
        if event["how"] == "turn":
            turn += 1
        rows.append((event["line"] or 0, index, str(base + event["line"] - 1 if base else event["line"])
                     if event["line"] else "-", f"#{event['id']:x}", event.get("holds") or "",
                     event["how"], turn if event["how"] == "turn" else "", event["reg"]))
    rows.sort(key=lambda r: (r[0], r[1]))
    print("scratch temporaries in code order (turn: number in the EAX, ECX, EDX rotation, which runs in\n"
          "layout order; hint: a preferred register, no turn):", file=out)
    table([r[2:] for r in rows], ("line", "temporary", "holds", "how", "turn", "register"), out)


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


def compare(passes, base, first, second, pass_number=None, out=sys.stdout, all_blocks=False):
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
        if not va and not vb and not all_blocks:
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
    print("  A, B: cost x pressure x weight where referenced (cost 2 per reference, 0 or 1 for a constant),\n"
          "  live: -pressure x weight where it lives through unused, .: neither; blocks where both add 0 are\n"
          "  left out" + ("" if all_blocks else " (--all-blocks shows them: a +0 is a reference or a lifetime that "
                         "scores nothing)"), file=out)


def print_held_constants(passes, base, out=sys.stdout):
    """Every constant (or address) piece that got a register, with the lines of the blocks that use it."""
    rows = [(entry["number"], row) for entry in passes for row in entry["candidates"].values()
            if row["sym"] and row["sym"]["kind"] == 13 and row.get("reg")]
    if not rows:
        print("no constant or address got a register", file=out)
        return
    print("constants and addresses that got a register (a constant is one candidate per value and piece):",
          file=out)
    table([(describe(row["sym"]), f"#{row['num']:x}", number, row["reg"],
            line_text([part["line"] for part in row["parts"] if part["line"]] or row["lines"], base, most=4))
           for number, row in rows], ("constant", "cand", "pass", "register", "lines of its uses"), out)
    print("  a constant in a register that is not listed here comes from elsewhere: a variable or temporary the\n"
          "  compiler knows holds that value (its register is in the table above), or a scratch value in ESI,\n"
          "  EDI, EBX or EBP once EAX, ECX and EDX are taken (--scratch)", file=out)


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


LISTING_REFERENCE = re.compile(r"(_[A-Za-z_]\w*\$\d*|\btv\d+)\[")


def listing_references(text, symbol):
    """{listing name: [source lines]} of the stack operands (`_name$[esp+8]`, `tv812[esp+4]`) in the PROC."""
    result, line = {}, None
    for entry in function_text(text, symbol):
        found = whyline.SOURCE_LINE.match(entry)
        if found:
            line = int(found.group(1))
            continue
        if whyline.CODE_LINE.match(entry):
            for name in LISTING_REFERENCE.findall(entry):
                result.setdefault(name, []).append(line)
    return result


def function_text(text, symbol):
    """The listing lines from `symbol`'s PROC to its ENDP."""
    lines, inside = [], False
    for line in text.splitlines():
        if line.startswith((symbol + "\tPROC", symbol + " PROC")):
            inside = True
        elif line.startswith((symbol + "\tENDP", symbol + " ENDP")):
            break
        elif inside:
            lines.append(line)
    return lines


def element_name(element, names):
    """The listing's name of a stack element: `tvNNN`, `_name$NNN` for a block local, else `_name$`."""
    if element["kind"] == 3:
        return f"tv{element['id']}"
    name = element["name"] or "?"
    numbered = f"{name}${element.get('uid')}"
    return numbered if numbered in names else name + "$"


def label(name):
    return plain(name).rstrip("$")


def slot_history(events, names):
    """The last run of ColorStackElements: (elements, slots, steps, before, after).

    slots: [{"made": element, "members": [elements]}] in creation order (the parameters' homes first);
    steps: [(element, text of the slots it tried, result)]; before/after: the slot table around the sort."""
    starts = [i for i, event in enumerate(events) if event["e"] == "elements"]
    if not starts:
        return [], [], [], None, None
    run = events[starts[-1]:]
    elements = run[0]["list"]
    by_bit = {element["bit"]: element for element in elements}
    slots, steps, before, after = [], [], None, None

    def reset(with_parameters):
        slots.clear()
        if with_parameters:
            for element in elements:
                if element["kind"] == 5:
                    slots.append({"made": element, "members": [element], "parameter": True})
    reset(True)
    for event in run[1:]:
        kind = event["e"]
        if kind == "home":
            element = by_bit.get(event["bit"])
            if element and event["slot"] < len(slots):
                slots[event["slot"]]["members"].append(element)
                steps.append((element, "", f"home of parameter {label(element_name(slots[event['slot']]['made'], names))}"
                              f" (slot {event['slot']})"))
        elif kind == "undo":
            reset(False)
            steps.append((None, "", "frame 0x70 bytes or more: parameter homes given up, all slots made again"))
        elif kind == "place":
            element = by_bit.get(event["bit"])
            if element is None:
                continue
            tried = []
            for attempt in event["tried"]:
                index, reason = attempt[0], attempt[1]
                if len(attempt) > 2:
                    users = [label(element_name(by_bit[b], names)) for b in attempt[2] if b in by_bit]
                    reason = "overlaps " + (", ".join(users[:2]) + (" ..." if len(users) > 2 else "") or "a user")
                tried.append(f"{index}: {reason}")
            if len(tried) > 3:
                tried = tried[:3] + [f"{len(tried) - 3} more refused"]
            if event["joined"] is None:
                slots.append({"made": element, "members": [element], "parameter": False})
                result = f"new slot {len(slots) - 1}"
            else:
                slots[event["joined"]]["members"].append(element)
                others = [label(element_name(m, names)) for m in slots[event["joined"]]["members"][:-1]]
                result = f"slot {event['joined']} (with {', '.join(others[:3])}{' ...' if len(others) > 3 else ''})"
            steps.append((element, "; ".join(tried), result))
        elif kind == "sort":
            if event["when"] == "before":
                before = event["slots"]
            else:
                after = event["slots"]
    return elements, slots, steps, before, after


def print_slots(events, listing, symbol, out=sys.stdout, base=0):
    lists = [event["list"] for event in events if event["e"] == "elements"]
    elements = lists[-1] if lists else []
    slots = listing_slots(listing, symbol)
    names = {name for name, _, _ in slots}
    references = listing_references(listing, symbol)
    _, made, steps, before, after = slot_history(events, names)
    order = {}
    for position, element in enumerate(elements, 1):
        order.setdefault(element_name(element, names), (position, element))
    final = {}
    for index, slot in enumerate(after or []):
        for bit in slot["members"]:
            final[bit] = index
    if len(lists) > 1:
        print(f"the slot sort ran {len(lists)} times for this function; the last run is shown", file=out)

    def lines_of(name):
        lines = references.get(name, [])
        return "-" if not lines else (str(min(lines)) if min(lines) == max(lines) else f"{min(lines)}-{max(lines)}")

    if steps:
        print("slot history: values in the sort's order; each tries the newest slot first, back to the first\n"
              "slot after the parameters, and joins the first it may share (size at least half its own, no\n"
              "overlap of lifetimes), else makes a new slot:", file=out)
        rows = [(label(element_name(slot["made"], names)), "", slot["made"]["size"], slot["made"]["count"], "",
                 f"slot {index} (parameter)") for index, slot in enumerate(made) if slot["parameter"]]
        for element, tried, result in steps:
            if element is None:
                rows.append(("-", "", "", "", "", result))
                continue
            name = element_name(element, names)
            rows.append((label(name), lines_of(name), element["size"], element["count"], tried or "-", result))
        table(rows, ("value", "lines", "size", "refs", "tried (slot: why not)", "result"), out)
        print(file=out)
    rows, seen = [], set()
    for name, offset, size in slots:
        position, element = order.get(name, (None, None))
        if element is not None:
            seen.add(name)
        rows.append((offset, name, size, element, position))
    for name, (position, element) in order.items():
        if name not in seen:
            rows.append((None, name, element["size"], element, position))
    rows.sort(key=lambda r: (r[0] is None, r[0] if r[0] is not None else 0, r[4] or 0))
    printed, last = [], None
    for offset, name, size, element, position in rows:
        if printed and offset != last:
            printed.append(None)
        last = offset
        printed.append(("-" if offset is None else f"{offset:+d}", label(name), size,
                        KINDS.get(element["kind"], "?") if element else "", element["count"] if element else "",
                        position or "", final.get(element["bit"], "") if element else "", lines_of(name),
                        "address taken" if element and element["address_taken"] else ""))
    if not printed:
        print("  no stack values (everything in registers)", file=out)
        return
    table(printed, ("offset", "name", "size", "kind", "refs", "order", "slot", "lines", "note"), out)
    if before is not None and after is not None:
        moved = []
        for index, slot in enumerate(before):
            target = next((j for j, other in enumerate(after) if other["members"] == slot["members"]), None)
            moved.append(f"{index}->{target}" if target is not None else f"{index}->?")
        print("  the slots were sorted (count per byte descending; frame above 0x80 bytes or a /GS cookie):\n"
              "  slot before -> after: " + " ".join(moved), file=out)
    print("  order: position in the slot sort's list (size ascending, then refs descending); refs: operand\n"
          "  count the sort uses; slot: the slot's number when the frame is laid out; lines: first to last\n"
          "  source line with an operand of it in our listing (not the compiler's liveness); offset from the\n"
          "  listing (negative: locals, positive: parameter homes; -: no slot in the listing); rows with one\n"
          "  offset share a slot", file=out)


# ---- retail's frame

def callee_pops(name):
    """Bytes of arguments a call's target removes itself, from its decorated name: None when it is not
    known (an undecorated C name is cdecl: 0)."""
    if not name:
        return None
    stdcall = re.fullmatch(r"_\w+@(\d+)", name)
    if stdcall:
        return int(stdcall.group(1))
    if name.startswith("?") and "@@" in name:
        code = name.split("@@", 1)[1]
        convention = code[1:2] if code[:1] in "YSKCDL" else code[2:3]
        return None if convention in ("E", "G", "I") else 0  # thiscall, stdcall, fastcall pop their own
    return 0


def stack_operands(code, va, name_of=lambda address: None):
    """([(address, offset, size)], notes): the stack operands of one function body, offset from esp at
    the entry (the return address at 0); size 0 for a `lea`.

    esp is followed through the code in address order: push, pop, sub/add esp, a callee that pops its
    arguments (by its decorated name; an imported function the pushes since the previous call when no
    `add esp` follows; any other is taken for cdecl). After a `jmp` or `ret` the next instruction takes the depth of the first jump seen to it,
    else (behind a `ret`) the depth before the epilogue. An operand based on ebp counts once ebp is set
    from esp."""
    from capstone import CS_AC_WRITE
    from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG, X86_REG_EBP, X86_REG_ESP
    instructions = fingerprint._decode(code, va)
    found, notes, depths = [], [], {}
    delta, frame, pushed, run, prologue, after_jump, aligned = 0, None, 0, None, True, False, False
    for index, i in enumerate(instructions):
        mnemonic, operands = i.mnemonic, i.operands
        if frame is not None and X86_REG_EBP in i.regs_access()[1] and mnemonic != "push" and \
                [op.reg for op in operands] != [X86_REG_EBP, X86_REG_ESP]:
            frame = None  # ebp becomes a register of the function's own
        if after_jump:
            if i.address in depths:
                delta = depths[i.address]
            elif after_jump == "ret" and run is not None:
                delta = run
            after_jump = False
        for operand in operands:
            if operand.type != X86_OP_MEM or i.reg_name(operand.mem.segment) in ("fs", "gs"):
                continue
            mem = operand.mem
            if mem.base == X86_REG_ESP and delta is not None:
                if mem.disp < pushed and mnemonic != "lea":
                    continue  # an argument being written for the next call
                offset = mem.disp + delta
            elif mem.base == X86_REG_EBP and frame is not None:
                offset = mem.disp + frame
            else:
                continue
            found.append((i.address, offset, operand.size if mnemonic != "lea" else 0))
        is_esp = bool(operands) and operands[0].type == X86_OP_REG and operands[0].reg == X86_REG_ESP
        epilogue = mnemonic == "pop" or (mnemonic in ("add", "mov", "lea") and is_esp)
        if epilogue and run is None:
            run = delta
        elif not epilogue and not mnemonic.startswith("ret"):
            run = None
        if prologue and not (mnemonic == "push" or (mnemonic == "sub" and is_esp)
                             or (mnemonic == "mov" and [op.reg for op in operands] == [X86_REG_EBP, X86_REG_ESP])):
            prologue, pushed = False, 0
        if mnemonic.startswith("ret"):
            after_jump = "ret"
            continue
        if mnemonic.startswith(("j", "loop")) and operands and operands[0].type == X86_OP_IMM:
            if delta is not None:
                depths.setdefault(operands[0].imm & 0xFFFFFFFF, delta)
            after_jump = mnemonic == "jmp"
            continue
        if mnemonic == "jmp":
            after_jump = True
            continue
        if delta is None:
            continue
        if mnemonic == "push":
            delta -= 4
            pushed += 4
        elif mnemonic == "pop":
            delta += 4
        elif mnemonic in ("sub", "add") and is_esp and operands[1].type == X86_OP_IMM:
            delta += operands[1].imm if mnemonic == "add" else -operands[1].imm
            if mnemonic == "sub" and not prologue and operands[1].imm <= 16:
                pushed += operands[1].imm  # room for arguments (a double), not the frame
        elif mnemonic == "and" and is_esp:
            notes.append(f"esp aligned at 0x{i.address:x}: offsets count from the aligned esp, and the "
                         "operands through ebp (the parameters) are left out")
            delta, frame, aligned = 0, None, True
        elif mnemonic == "mov" and [op.reg for op in operands] == [X86_REG_EBP, X86_REG_ESP]:
            frame = None if aligned else delta
        elif mnemonic == "mov" and [op.reg for op in operands] == [X86_REG_ESP, X86_REG_EBP] and frame is not None:
            delta = frame
        elif mnemonic == "call":
            following = instructions[index + 1] if index + 1 < len(instructions) else None
            cleans = following is not None and following.mnemonic == "add" and following.operands and \
                following.operands[0].type == X86_OP_REG and following.operands[0].reg == X86_REG_ESP
            target = operands[0].imm & 0xFFFFFFFF if operands and operands[0].type == X86_OP_IMM else None
            imported = bool(operands) and operands[0].type == X86_OP_MEM and not operands[0].mem.base \
                and not operands[0].mem.index
            if target is not None:
                pops = callee_pops(name_of(target)) or 0
            else:  # through the import table: a Windows function pops its arguments; others are cdecl
                pops = 0 if cleans or not imported else pushed
            delta += pops
            pushed = 0
    return found, notes


def listing_operands(text, symbol):
    """{code offset: [listing names]} of the stack operands named in the listing."""
    result = {}
    for line in function_text(text, symbol):
        found = whyline.CODE_LINE.match(line)
        if found:
            names = LISTING_REFERENCE.findall(line)
            if names:
                result[int(found.group(1), 16)] = names
    return result


def listing_shift(operands, va, named, slots):
    """(shift, agreeing, total): the listing's offset of a slot minus our entry-relative offset, as most
    named operands give it, and how many named operands agree with it (the check of the esp tracking)."""
    where = {name: (offset, size) for name, offset, size in slots}
    votes, by_address, pairs = {}, {}, []
    for address, offset, _ in operands:
        by_address.setdefault(address - va, []).append(offset)
    for code_offset, names in named.items():
        offsets = by_address.get(code_offset, [])
        for name in names:
            if name in where and offsets:
                pairs.append((where[name], offsets))
                for offset in set(offsets):
                    votes[where[name][0] - offset] = votes.get(where[name][0] - offset, 0) + 1
    if not votes:
        return 0, 0, 0
    shift = max(votes, key=lambda k: votes[k])
    agreeing = sum(any(start <= offset + shift < start + max(size, 1) for offset in offsets)
                   for (start, size), offsets in pairs)
    return shift, agreeing, len(pairs)


def frame_rows(ours, theirs, slots, shift):
    """Rows (offset, size, our names, our count, retail count, mark) of both frames by offset."""
    names, spans = {}, []
    for name, offset, size in slots:
        names.setdefault(offset, []).append(label(name))
        spans.append((offset, size, label(name)))

    def inside(offset):
        """`name+k` for an offset inside a slot that does not start there."""
        return ", ".join(sorted({f"{name}+{offset - start}" for start, size, name in spans
                                 if start < offset < start + size}))

    def by_offset(found):
        result = {}
        for _, offset, size in found:
            entry = result.setdefault(offset + shift, [set(), 0])
            if size:
                entry[0].add(size)
            entry[1] += 1
        return result
    mine, retail = by_offset(ours), by_offset(theirs)
    rows = []
    for offset in sorted(set(mine) | set(retail) | set(names)):
        a, b = mine.get(offset, [set(), 0]), retail.get(offset, [set(), 0])
        sizes = "/".join(str(x) for x in sorted(a[0] | b[0])) or "lea"
        if offset in names and not b[1]:
            mark = "no counterpart in retail"
        elif not a[1] and b[1]:
            mark = "retail only"
        elif a[1] != b[1]:
            mark = "count differs"
        elif a[0] != b[0]:
            mark = "size differs"
        else:
            mark = ""
        rows.append((f"{offset:+d}", sizes, ", ".join(names.get(offset, [])) or inside(offset) or "-", a[1] or "-",
                     b[1] or "-", mark))
    return rows


def print_retail_frame(symbol, obj_path, listing, out=sys.stdout):
    """Our frame next to retail's, both read from the code with the same esp tracking."""
    from tools.binary import COFF, relocate_function
    from tools.lib import bindings_for, project, retail
    records = load_symbols()
    try:
        record = whyline.find_record(symbol, records)
    except ValueError:
        raise TraceError(f"{symbol} has no single retail address in config/symbols.csv; no retail frame")
    try:
        pe = retail(project()["target"])
    except ValueError as error:
        raise TraceError(f"no retail frame: {error}")
    if not fingerprint.diffclass.available():
        raise TraceError("capstone is required for --retail (pip install capstone)")
    va, size = record["address"], record["size"]
    original = pe.read_va(va, size)
    code, _ = relocate_function(COFF(obj_path), record["symbol"], va, bindings_for(records))
    name_of = {r["address"]: r["symbol"] for r in records if r["address"] is not None}.get
    ours, our_notes = stack_operands(code, va, name_of)
    theirs, their_notes = stack_operands(original, va, name_of)
    slots = listing_slots(listing, symbol)
    shift, agreeing, total = listing_shift(ours, va, listing_operands(listing, symbol), slots)
    print(f"retail frame at 0x{va:08x}: stack operands by offset, both sides read from the code and put on\n"
          f"our listing's offsets (tracked offset {shift:+d}); lea: an address taken; count: operands:", file=out)
    table(frame_rows(ours, theirs, slots, shift), ("offset", "size", "ours", "our count", "retail count", "mark"),
          out)
    for note in our_notes + [f"retail: {note}" for note in their_notes]:
        print("  " + note, file=out)
    print(f"  check of the esp tracking on our code: {agreeing} of {total} named operands fall on their slot"
          + ("" if agreeing == total else "; the others (and retail's operands near them) are misplaced"), file=out)


# ---- operands

def symbol_numbers(events):
    """[(kind, number, name)] of the function's parameters, locals, globals and statics, by number."""
    found = {}
    for event in events:
        if event["e"] == "phase":
            for kind, number, name in event.get("symbols", []):
                found[(kind, number)] = name
        elif event["e"] == "compare":
            for kind, number, name in event["syms"]:
                if kind != 3:
                    found.setdefault((kind, number), name)
    return sorted(((kind, number, name) for (kind, number), name in found.items()), key=lambda r: r[1])


def print_operands(events, out=sys.stdout, constants=False, base=0):
    numbers = symbol_numbers(events)
    if numbers:
        print("symbol numbers of the function (a plain variable's key is 0x10000 | number << 5). They follow the\n"
              "first reference in the function, not the declaration order: the parameters from the last one,\n"
              "then the locals, the globals from 0x20:", file=out)
        table([(KINDS.get(kind, kind), f"#{number:x}", describe({"kind": kind, "id": number, "name": name}),
                f"{0x10000 | number << 5:#x}") for kind, number, name in numbers],
              ("kind", "number", "name", "key"), out)
        print(file=out)
    phases, phase, hidden, entries = OrderedDict(), "start", {}, OrderedDict()
    for event in events:
        if event["e"] == "phase":
            phase = event["name"]
            entries[phase] = OrderedDict()
        elif event["e"] == "compare":
            a, ka, b, kb = event["a"], event["ka"], event["b"], event["kb"]
            if kb > ka:
                a, ka, b, kb = b, kb, a, ka
            pairs = phases.setdefault(phase, OrderedDict())
            line = event.get("line") or 0
            where = (base + line - 1 if base else line) if line else None
            table_entries = entries.setdefault(phase, OrderedDict())
            for name in re.findall(r"tmp#([0-9a-f]+)", a + " " + b):
                entry = table_entries.setdefault(int(name, 16), {"line": where, "definition": None})
                entry["line"] = entry["line"] or where
            for kind, number, text in event["syms"]:
                if kind == 3 and number in table_entries and "?" not in text:
                    table_entries[number]["definition"] = text
            if kb < 0x10000 and not constants:
                hidden[phase] = hidden.get(phase, 0) + 1
                continue
            key = (a, ka, b, kb)
            if key not in pairs:
                pairs[key] = [0, where]
            pairs[key][0] += 1
    for number, (phase, pairs) in enumerate(phases.items(), 1):
        last = number == len(phases)
        skipped = f", {hidden[phase]} against a constant not shown (--constants)" if hidden.get(phase) else ""
        print(f"phase: {phase}{' (decides the code)' if last else ''}, {sum(c for c, _ in pairs.values())} "
              f"comparisons{skipped}", file=out)
        rows = [(str(where or "-"), a, f"{ka:#x}", "=" if ka == kb else ">", b, f"{kb:#x}", f"x{count}" if count > 1 else "")
                for (a, ka, b, kb), (count, where) in pairs.items()]
        table(rows, ("line", "first", "key", "", "second", "key", "seen"), out)
        if last and entries.get(phase):
            print("  table entries (tmp#N, numbered in the order the optimiser makes them; the key of *(tmp) uses\n"
                  "  only the number mod 4):", file=out)
            table([(f"tmp#{n:x}", n % 4, entry["definition"] or "not observable",
                    str(entry["line"] or "-")) for n, entry in sorted(entries[phase].items())],
                  ("entry", "mod 4", "stands for", "first line"), out)
        print(file=out)
    print("  first: the operand evaluated first (the larger key); =: equal keys, the written order stays;\n"
          "  line: the source line of the comparison (of the instruction the optimiser works on where the\n"
          "  tree has none); cvt: the conversion around a float operand", file=out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("view", choices=("registers", "slots", "operands"))
    parser.add_argument("unit", help="source file of the function, e.g. src/legogame/shop.cpp")
    parser.add_argument("function", help="C name, linker name or original VA (0x...)")
    parser.add_argument("--compare", nargs=2, metavar=("A", "B"), help="registers: two candidates block by block")
    parser.add_argument("--pass", dest="pass_number", type=int, help="registers: the pass for --compare")
    parser.add_argument("--all-blocks", action="store_true",
                        help="registers --compare: also blocks where both candidates score 0")
    parser.add_argument("--scratch", action="store_true", help="registers: also the scratch temporaries")
    parser.add_argument("--retail", action="store_true",
                        help="slots: also retail's stack operands by offset next to ours")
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
        base = function_base(listing, symbol, (ROOT / args.unit).read_text(errors="replace"))
        if args.view == "registers":
            passes = split_passes(events)
            if args.compare:
                compare(passes, base, *args.compare, pass_number=args.pass_number, all_blocks=args.all_blocks)
            else:
                print_registers(passes, base, everything=args.all)
                print_held_constants(passes, base)
                if args.scratch:
                    print_scratch(events, base)
        elif args.view == "slots":
            print_slots(events, listing, symbol, base=base)
            if args.retail:
                print()
                print_retail_frame(symbol, OUT / (Path(args.unit).stem + ".obj"), listing)
        else:
            print_operands(events, constants=args.constants, base=base)
    except TraceError as error:
        print(f"c2trace: {error}", file=sys.stderr)
        return 1
    print(f"({time.time() - began:.1f} s)", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
