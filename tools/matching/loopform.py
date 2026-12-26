#!/usr/bin/env python3
"""List differing functions whose counted loops end in a different form on the two sides.

VC8 strength-reduces a counted loop over a global array in one of two ways:

- offset form: `xor r,r / ... [r+array] ... / add r,size / cmp r,n*size` (the bound is a small
  multiple of the step); an unsigned index gives it;
- pointer form: `mov r,array / ... [r] ... / add r,size / cmp r,&array[n]` (the bound is a data
  address); a signed index, or a pointer walked by the source, gives it.

A third ending keeps the counter itself (`add r,1 / cmp r,n`). For every function that is
`different` in matching.json this counts, on retail and on our linked exe, the loop-end
compares of each form (capstone over both images, no objdiff), and prints the functions where
the counts differ. Needs a current link (`make link`) and matching.json.

    python3 tools/matching/loopform.py | sort -rn
    python3 tools/matching/loopform.py --show Hub_Update
"""
import argparse
import bisect
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))

from capstone import CS_ARCH_X86, CS_MODE_32, Cs  # noqa: E402

from compare.binary import PE  # noqa: E402
from tools.lib import load_json  # noqa: E402

REG = r"e(?:[abcd]x|si|di|bp)"
ADD = re.compile(rf"^({REG}), (0x[0-9a-f]+|\d+)$")
CMP = re.compile(rf"^({REG}), (0x[0-9a-f]+|\d+)$")


def our_functions(map_path):
    """Linker symbol -> address of our .text, and the sorted starts (to bound each function)."""
    addresses = {}
    for line in map_path.read_text(errors="replace").splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[0].startswith("0001:"):
            try:
                addresses[parts[1]] = int(parts[2], 16)
            except ValueError:
                pass
    return addresses, sorted(set(addresses.values()))


def disassemble(pe, start, size):
    cs = Cs(CS_ARCH_X86, CS_MODE_32)
    return [(i.address, i.mnemonic, i.op_str) for i in cs.disasm(pe.read_va(start, size), start)]


def loop_ends(code, low, high):
    """(offset, pointer, counter) loop-end compares: `add r,k` then `cmp r,imm` within three instructions."""
    counts = [0, 0, 0]
    sites = []
    for i, (_, mnemonic, operands) in enumerate(code):
        added = ADD.match(operands) if mnemonic == "add" else None
        if not added:
            continue
        for _, next_mnemonic, next_operands in code[i + 1:i + 4]:
            compared = CMP.match(next_operands) if next_mnemonic == "cmp" else None
            if not compared or compared.group(1) != added.group(1):
                continue
            step, bound = int(added.group(2), 0), int(compared.group(2), 0)
            if low <= bound < high:
                kind = 1
            elif step == 1:
                kind = 2
            elif step > 1 and bound % step == 0 and any(
                    low <= int(found, 16) < high for _, _, op in code[max(0, i - 40):i]
                    for found in re.findall(rf"\[{added.group(1)} \+ 0x([0-9a-f]{{6,}})\]", op)):
                kind = 0
            else:
                break
            counts[kind] += 1
            sites.append((kind, code[max(0, i - 4):i + 4]))
            break
    return tuple(counts), sites


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--show", action="append", default=[], help="print the loop ends of this function")
    args = parser.parse_args()
    retail = PE(ROOT / load_json(ROOT / "config/project.json")["target"]["exe"])
    ours = PE(ROOT / "build/LEGOStarWarsSaga.exe")
    addresses, starts = our_functions(ROOT / "build/LEGOStarWarsSaga.map")
    low, high = 0x7e0000, 0x3000000
    names = ("offset", "pointer", "counter")
    for row in json.loads((ROOT / "matching.json").read_text())["functions"]:
        if row["exact_match"] or not row.get("address") or not row.get("target_size"):
            continue
        symbol, size = row["symbol"], row["target_size"]
        if symbol not in addresses or (args.show and row["name"] not in args.show):
            continue
        start = addresses[symbol]
        index = bisect.bisect_right(starts, start)
        end = min(starts[index] if index < len(starts) else start + size + 64, start + size + 64)
        theirs, their_sites = loop_ends(disassemble(retail, int(row["address"], 16), size), low, high)
        mine, my_sites = loop_ends(disassemble(ours, start, end - start), low, high)
        if row["name"] in args.show:
            for label, sites in (("retail", their_sites), ("ours", my_sites)):
                for kind, window in sites:
                    print(f"{label:6} {names[kind]:7} " + " | ".join(f"{m} {o}" for _, m, o in window))
        elif theirs[:2] != mine[:2]:
            print(f"{row.get('objdiff_percent') or 0:6.2f} {row['name']} retail offset/pointer/counter "
                  f"{'/'.join(map(str, theirs))} ours {'/'.join(map(str, mine))}")


if __name__ == "__main__":
    main()
