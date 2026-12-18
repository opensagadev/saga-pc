#!/usr/bin/env python3
"""Structural differences of a function: the facts register allocation and instruction order cannot change.

    python3 tools/matching/fingerprint.py ResetPlayer DrawPanel   # C name, linker name or 0xVA
    python3 tools/matching/fingerprint.py --summary               # functions and bytes per group
    python3 tools/matching/fingerprint.py --next --group A -n 5   # work queue: largest open functions

A function's report is followed by its row of config/functions-open.csv: `tried` (approaches that did not
help, with their result) and `lead` (the best current idea, or `parked:` and the reason). The file has one
row per function with status "different"; tools/match.py --update adds and removes rows and never changes
the text, tools/check.py checks the addresses and the cell cap, and tools/proof.py requires new text when a
function's row in matching.json changed. `--next` lists the largest differing functions whose lead does not
start with `parked:`, from matching.json.

The objdiff percent can fall when one of several defects is fixed, because registers shift. These
facts do not shift, so they say better what is still wrong:

  calls     direct call targets and tail jumps that leave the function, named by config/symbols.csv;
            calls through the import table by import; indirect calls by form ("[reg+0x10]", "reg")
  branches  number of conditional branches, number of returns
  fields    accesses through a non-stack base register as (displacement, size, read or write);
            `lea` is counted apart as (displacement)
  globals   accesses to absolute addresses as (address, size, read or write), named where known
  frame     the `sub esp, N` of the prologue and the callee-saved registers pushed before written

Instruction count and x87 instruction count are shown as information only. Reads and writes come
from capstone's operand access, which is reliable for integer and SSE instructions; for x87 stores it
says "read", so FPU_STORES names them. A memory operand of an instruction inside the function's own
extent is a jump or index table: code after the lowest such address is not decoded.

Each function falls in the first group whose rule applies:

  A  calls differ, or the number of conditional branches or returns
  B  same calls and branches, but a field or global access count differs
  C  none of those, but the frame size, the saved registers or the multiset of mnemonics differs
  D  the same instructions: only their order or registers differ

The structural distance adds the calls, field and global accesses that one side has more often than the
other (each counted once per occurrence), |branch delta| + |return delta|, 1 when the frame size differs
and the saved registers only one side pushes. It is 0 for group D and for exact functions.

The command line compiles the unit again like whyline.py, so it reports the working tree. `--summary`
reads the "structure" fields that tools/match.py records in matching.json.
"""
import argparse
import bisect
import collections
import csv
import io
import json
from pathlib import Path
import sys

if __package__:
    from .. import diffclass
    from . import whyline
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from tools import diffclass
    from tools.matching import whyline

ROOT = Path(__file__).resolve().parents[2]
OPEN = ROOT / "config/functions-open.csv"
OPEN_COLUMNS = ("address", "name", "tried", "lead")
CELL_LIMIT = 600
PARKED = "parked:"
GROUPS = "ABCD"
HINTS = 8
SIZES = {1: "byte", 2: "word", 4: "dword", 6: "fword", 8: "qword", 10: "tword", 16: "xmmword"}
FPU_STORES = {"fst", "fstp", "fist", "fistp", "fisttp", "fbstp", "fnstcw", "fstcw", "fnstsw", "fstsw",
              "fnstenv", "fstenv", "fnsave", "fsave"}
SAVED = ("ebx", "esi", "edi", "ebp")
PARTS = {"ebx": "ebx", "bx": "ebx", "bl": "ebx", "bh": "ebx", "esi": "esi", "si": "esi", "edi": "edi",
         "di": "edi", "ebp": "ebp", "bp": "ebp"}
_ENGINE = None


def _engine():
    global _ENGINE
    if _ENGINE is None:
        import capstone
        _ENGINE = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        _ENGINE.detail = True
    return _ENGINE


def namer(records):
    """name(address): the first symbol at the address, `symbol+0xN` inside a sized one, else the address."""
    exact, starts, spans = {}, [], []
    for record in records:
        address = record["address"]
        if address is None:
            continue
        name = whyline.display_name(record["symbol"].lstrip("@")) or record["symbol"]
        if address not in exact:
            exact[address] = name
            if record["size"]:
                starts.append(address)
                spans.append((address, record["size"], name))

    def name(address):
        if address in exact:
            return exact[address]
        index = bisect.bisect_right(starts, address) - 1
        if index >= 0 and address < spans[index][0] + spans[index][1]:
            return f"{spans[index][2]}+0x{address - spans[index][0]:x}"
        return f"0x{address:08x}"
    return name


def _decode(code, va):
    """Instructions before the first in-function table (see the module docstring)."""
    from capstone.x86 import X86_OP_MEM
    instructions = list(_engine().disasm(bytes(code), va))
    tables = [op.mem.disp & 0xffffffff for i in instructions for op in i.operands
              if op.type == X86_OP_MEM and op.mem.base == 0 and va <= op.mem.disp & 0xffffffff < va + len(code)]
    if tables:
        end = min(tables)
        instructions = [i for i in instructions if i.address + i.size <= end]
    return instructions


def _memory_form(operand):
    mem = operand.mem
    form = "reg" if mem.base else ""
    if mem.index:
        form += ("+" if form else "") + f"reg*{mem.scale}"
    if mem.disp or not form:
        form += f"{'+' if form and mem.disp >= 0 else ''}{mem.disp if not form else hex(mem.disp)}"
    return f"[{form}]"


def features(code, va):
    """Structural facts of one function body at `va`."""
    from capstone import CS_AC_WRITE
    from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG, X86_REG_EBP, X86_REG_ESP
    instructions = _decode(code, va)
    end = va + len(code)
    found = {"calls": collections.Counter(), "branches": 0, "returns": 0, "fields": collections.Counter(),
             "globals": collections.Counter(), "frame": 0, "saved": [], "instructions": len(instructions),
             "x87": 0, "mix": collections.Counter()}
    frame_pointer, prologue, written = False, True, set()
    for i in instructions:
        mnemonic = i.mnemonic
        found["mix"][mnemonic] += 1
        operands = i.operands
        if mnemonic in ("call", "jmp") and len(operands) == 1:
            prologue = False
            operand = operands[0]
            if operand.type == X86_OP_IMM:
                target = operand.imm & 0xffffffff
                if mnemonic == "call" or not va <= target < end:
                    found["calls"][target] += 1
            elif operand.type == X86_OP_MEM and operand.mem.base == 0 and operand.mem.index == 0:
                found["calls"][("import", operand.mem.disp & 0xffffffff)] += 1
            elif operand.type == X86_OP_MEM and operand.mem.base == 0:
                pass  # switch through a jump table
            else:
                form = "reg" if operand.type == X86_OP_REG else _memory_form(operand)
                found["calls"][("indirect", form if mnemonic == "call" else "jmp " + form)] += 1
            continue
        if mnemonic.startswith(("j", "loop")):
            prologue = False
            found["branches"] += 1
            continue
        if mnemonic.startswith("ret"):
            found["returns"] += 1
            continue
        if mnemonic.startswith("f"):
            found["x87"] += 1
        if prologue:
            if (mnemonic == "push" and operands[0].type == X86_OP_REG
                    and PARTS.get(i.reg_name(operands[0].reg)) in SAVED
                    and PARTS[i.reg_name(operands[0].reg)] not in written):
                found["saved"].append(PARTS[i.reg_name(operands[0].reg)])
            elif (mnemonic == "sub" and operands[0].type == X86_OP_REG and operands[0].reg == X86_REG_ESP
                    and operands[1].type == X86_OP_IMM and not found["frame"]):
                found["frame"] = operands[1].imm
            if mnemonic == "mov" and [op.reg for op in operands] == [X86_REG_EBP, X86_REG_ESP]:
                frame_pointer = True
            written.update(PARTS[i.reg_name(r)] for r in i.regs_access()[1] if i.reg_name(r) in PARTS)
        for operand in operands:
            if operand.type != X86_OP_MEM or i.reg_name(operand.mem.segment) in ("fs", "gs"):
                continue
            mem = operand.mem
            if mem.base == X86_REG_ESP or (mem.base == X86_REG_EBP and frame_pointer):
                continue
            if mnemonic == "lea":
                if mem.base:
                    found["fields"][("lea", mem.disp)] += 1
                continue
            write = bool(operand.access & CS_AC_WRITE) or (mnemonic in FPU_STORES)
            access = "write" if write else "read"
            if mem.base == 0:
                found["globals"][(mem.disp & 0xffffffff, operand.size, access, bool(mem.index))] += 1
            else:
                found["fields"][(mem.disp, operand.size, access)] += 1
    return found


def _offset(value):
    return f"-0x{-value:x}" if value < 0 else f"+0x{value:x}"


def _counts(key_text, retail, ours):
    """[(weight, text)] for each key whose count differs."""
    rows = []
    for key in sorted(retail.keys() | ours.keys(), key=repr):
        a, b = retail[key], ours[key]
        if a != b:
            rows.append((abs(a - b), f"{key_text(key)} retail {a} ours {b}"))
    return sorted(rows, key=lambda row: -row[0])


def compare(retail_code, our_code, va, name=None):
    """{"group", "distance", "differences": [(kind, text)], "retail", "ours"} of one function.

    `name(address)` names call targets and globals (see `namer`); without it they show as addresses."""
    name = name or (lambda address: f"0x{address:08x}")
    retail, ours = features(retail_code, va), features(our_code, va)
    differences, distance = [], 0

    def call_name(target):
        if isinstance(target, int):
            return name(target)
        if target[0] == "import":
            return f"[{name(target[1])}]"
        return "indirect " + target[1]

    for side, counter in (("retail-only", retail["calls"] - ours["calls"]),
                          ("ours-only", ours["calls"] - retail["calls"])):
        for target, count in sorted(counter.items(), key=lambda item: (-item[1], call_name(item[0]))):
            differences.append(("calls", f"call {side} {call_name(target)}{f' x{count}' if count > 1 else ''}"))
            distance += count
    for key, label in (("branches", "conditional branches"), ("returns", "returns")):
        if retail[key] != ours[key]:
            differences.append(("branches", f"{label} retail {retail[key]} ours {ours[key]}"))
            distance += abs(retail[key] - ours[key])
    group = "A" if differences else None

    def field_text(key):
        if key[0] == "lea":
            return f"lea {_offset(key[1])}"
        return f"field {_offset(key[0])} {SIZES.get(key[1], key[1])} {key[2]}"

    def global_text(key):
        return f"global {name(key[0])}{'[]' if key[3] else ''} {SIZES.get(key[1], key[1])} {key[2]}"

    accesses = (_counts(field_text, retail["fields"], ours["fields"])
                + _counts(global_text, retail["globals"], ours["globals"]))
    differences += [("accesses", text) for _, text in sorted(accesses, key=lambda row: -row[0])]
    distance += sum(weight for weight, _ in accesses)
    if group is None and accesses:
        group = "B"
    before = len(differences)
    if retail["frame"] != ours["frame"]:
        differences.append(("frame", f"frame retail 0x{retail['frame']:x} ours 0x{ours['frame']:x}"))
        distance += 1
    saved_retail, saved_ours = collections.Counter(retail["saved"]), collections.Counter(ours["saved"])
    for side, counter in (("retail-only", saved_retail - saved_ours), ("ours-only", saved_ours - saved_retail)):
        if counter:
            differences.append(("frame", f"saved {side} {' '.join(sorted(counter.elements()))}"))
            distance += sum(counter.values())
    if retail["mix"] != ours["mix"]:
        parts = [f"{side} " + " ".join(f"{m}{f' x{n}' if n > 1 else ''}" for m, n in
                                     sorted(counter.items(), key=lambda item: (-item[1], item[0]))[:6])
                 + (" ..." if len(counter) > 6 else "")
                 for side, counter in (("retail-only", retail["mix"] - ours["mix"]),
                                       ("ours-only", ours["mix"] - retail["mix"])) if counter]
        differences.append(("mix", "mnemonics " + "; ".join(parts)))
    if group is None:
        group = "C" if len(differences) > before else "D"
    return {"group": group, "distance": distance, "differences": differences, "retail": retail, "ours": ours}


def fields(retail_code, our_code, va, name=None):
    """The matching.json fields of a differing function: "structure" and "hints"."""
    result = compare(retail_code, our_code, va, name)
    return {"structure": {"group": result["group"], "distance": result["distance"]},
            "hints": [text for _, text in result["differences"][:HINTS]]}


def print_report(label, result, out=sys.stdout):
    retail, ours = result["retail"], result["ours"]
    print(f"{label}: group {result['group']}, distance {result['distance']} "
          f"(instructions {retail['instructions']}/{ours['instructions']}, "
          f"x87 {retail['x87']}/{ours['x87']} retail/ours)", file=out)
    for _, text in result["differences"]:
        print(f"  {text}", file=out)


def summary(rows):
    """{group: (functions, retail bytes)} of rows with a "structure" field."""
    result = {group: [0, 0] for group in GROUPS}
    for row in rows:
        if "structure" in row:
            entry = result[row["structure"]["group"]]
            entry[0] += 1
            entry[1] += row["target_size"] or 0
    return result


def parse_open(text):
    """{address: row} of the text of config/functions-open.csv."""
    return {row["address"]: row for row in csv.DictReader(io.StringIO(text))}


def read_open(path=None):
    path = Path(path or OPEN)
    return parse_open(path.read_text()) if path.is_file() else {}


def different(rows):
    return [row for row in rows if row.get("status") == "different"]


def sync_open(rows, current):
    """The open-function rows for the report's function rows: one per differing function, sorted by
    address, with the report's name and the `tried` and `lead` text of `current` ({address: row})."""
    result = []
    for row in sorted(different(rows), key=lambda row: int(row["address"], 16)):
        old = current.get(row["address"], {})
        result.append({"address": row["address"], "name": row["name"],
                       "tried": old.get("tried") or "", "lead": old.get("lead") or ""})
    return result


def format_open(rows):
    out = io.StringIO()
    writer = csv.DictWriter(out, OPEN_COLUMNS, lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return out.getvalue()


def write_open(rows, path=None):
    """Rewrite config/functions-open.csv for the report's function rows (tools/match.py --update)."""
    path = Path(path or OPEN)
    path.write_text(format_open(sync_open(rows, read_open(path))))


def open_errors(rows, current):
    """Problems of config/functions-open.csv ({address: row}) against the report's function rows."""
    expected = {row["address"] for row in different(rows)}
    errors = [f"{a}: differing function has no row" for a in sorted(expected - set(current))]
    errors += [f"{a}: not a differing function" for a in sorted(set(current) - expected)]
    for address, row in sorted(current.items()):
        for column in ("tried", "lead"):
            if len(row.get(column) or "") > CELL_LIMIT:
                errors.append(f"{address}: {column} is {len(row[column])} characters (at most {CELL_LIMIT})")
    return errors


def queue(rows, current, group=None, min_size=0):
    """Differing functions by size, largest first, without the parked ones."""
    found = [row for row in different(rows) if "structure" in row
             and (group is None or row["structure"]["group"] == group)
             and (row["target_size"] or 0) >= min_size
             and not (current.get(row["address"], {}).get("lead") or "").startswith(PARKED)]
    return sorted(found, key=lambda row: (-(row["target_size"] or 0), row["address"]))


def print_record(row):
    """The `tried` and `lead` text of a config/functions-open.csv row."""
    if row is not None:
        print(f"  tried: {row.get('tried') or '-'}")
        print(f"  lead:  {row.get('lead') or '-'}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("functions", nargs="*", help="C name, linker name or original VA (0x...)")
    parser.add_argument("--summary", action="store_true", help="functions and bytes per group in matching.json")
    parser.add_argument("--next", action="store_true",
                        help="the largest differing functions that are not parked (config/functions-open.csv)")
    parser.add_argument("--group", choices=list(GROUPS), help="with --next: only this group")
    parser.add_argument("--min-size", type=int, default=0, help="with --next: at least this many retail bytes")
    parser.add_argument("-n", type=int, default=10, dest="count", help="with --next: how many (default 10)")
    parser.add_argument("--report", type=Path, default=ROOT / "matching.json")
    parser.add_argument("--open", type=Path, default=OPEN, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    if args.next:
        current = read_open(args.open)
        for row in queue(json.loads(args.report.read_text())["functions"], current, args.group,
                         args.min_size)[:args.count]:
            percent = row.get("objdiff_percent")
            print(f"{row['address']} {row['name']} size {row['target_size']} group {row['structure']['group']} "
                  f"distance {row['structure']['distance']}"
                  + (f" objdiff {percent:.2f}%" if percent is not None else ""))
            print_record(current.get(row["address"]))
        return 0
    if not diffclass.available():
        parser.error("capstone is required (pip install capstone)")
    if args.summary:
        rows = json.loads(args.report.read_text())["functions"]
        counts = summary(rows)
        if not any(count for count, _ in counts.values()):
            print("No structure fields recorded; run make match")
            return 1
        for group in GROUPS:
            print(f"{group} {counts[group][0]:6} functions {counts[group][1]:9} bytes")
        print(f"  {sum(c for c, _ in counts.values()):6} functions {sum(b for _, b in counts.values()):9} bytes")
    if not args.functions and not args.summary:
        parser.error("name a function or pass --summary or --next")
    from tools.lib import load_symbols
    name = namer(load_symbols()) if args.functions else None
    current = read_open(args.open)
    for function in args.functions:
        try:
            record, unit, original, base, _ = whyline.current_bytes(function)
        except ValueError as error:
            parser.error(str(error))
        label = f"{whyline.display_name(record['symbol'])} 0x{record['address']:08x} size {record['size']}"
        if original == base:
            print(f"{label}: exact")
            continue
        print_report(label, compare(original, base, record["address"], name))
        print_record(current.get(f"0x{record['address']:08x}"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
