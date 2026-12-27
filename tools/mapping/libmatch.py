#!/usr/bin/env python3
"""Identify statically linked VC8 runtime and DirectX SDK functions in the retail executable.

The original was linked with /MT against the same VC8 SP1 libcmt.lib/libcpmt.lib
that the pinned toolchain ships, and with the August 2007 DirectX SDK's dxerr9.lib.
compare/libmatch.py of tools/decomp-tools finds their functions in code the symbol map
does not have. Accepted functions and derived symbols are added to config/symbols.csv;
the archive members are recorded in config/library-objects.json so match.py
compares them like compiled sources.
"""
import argparse
import csv
import io
import json
from pathlib import Path
import sys

if __package__:
    from ..lib import (ROOT, archive_members, archive_path, bindings_for, compiled_objects, library_entries,
                      library_member_path, load_symbols, project, retail)
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from tools.lib import (ROOT, archive_members, archive_path, bindings_for, compiled_objects, library_entries,
                           library_member_path, load_symbols, project, retail)
from compare import libmatch  # noqa: E402

ARCHIVES = ("libcmt.lib", "libcpmt.lib", "dxsdk/DxErr9.lib")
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


def decoded_extents():
    """(start, end) of the unmapped functions tools/unmapped.py decodes."""
    from tools.unmapped import Context, function_extents, member_ranges
    config = project()
    ctx = Context(retail(config["target"]), load_symbols(), member_ranges())
    return [(e.start, e.end) for e in function_extents(ctx) if e.kind == "function"]


def members():
    for archive in ARCHIVES:
        for index, member, body in archive_members(archive_path(archive)):
            yield archive, index, member, library_member_path(archive, index, body)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="Update symbols.csv and library-objects.json")
    args = parser.parse_args()
    target = project()["target"]
    pe = retail(target)
    text_va, text_size = int(target["text_va"], 16), int(target["text_size"], 16)
    records = load_symbols()
    bindings = bindings_for(records)
    ours = {s["name"] for obj in compiled_objects().values() for s in obj.defined_symbols()}
    accepted, replaced, _, needed = libmatch.find(
        libmatch.scan(members(), pe.read_va(text_va, text_size), text_va), records, bindings,
        {item["address"]: item["name"] for item in pe.imports()}, ours,
        {(e["archive"], e["index"]): e["symbols"] for e in library_entries()}, decoded_extents())
    ctypes = import_types([name for name in needed if name.startswith("__imp__")])
    total = sum(len(c["region"]["bytes"]) for c in accepted)
    print(f"Accepted {len(accepted)} runtime functions ({total} bytes); "
          f"{len(needed) - len(accepted)} derived references")
    if not args.write:
        for c in accepted:
            print(f"  {c['va']:#x} {len(c['region']['bytes']):>5} {c['member']} {c['symbol']}")
        return 0

    entries = {(e["archive"], e["index"]): e for e in library_entries()}
    for c in accepted:
        entry = entries.setdefault((c["archive"], c["index"]), {"archive": c["archive"], "index": c["index"],
                                                                 "member": c["member"], "symbols": []})
        if c["symbol"] not in entry["symbols"]:
            entry["symbols"].append(c["symbol"])
    CONFIG.write_text(json.dumps({
        "description": "Statically linked VC8 runtime and DirectX SDK code and named observed data views "
                       "from pinned archives; unknown native data allocations receive zero credit.",
        "entries": sorted(entries.values(), key=lambda e: (e["archive"], e["index"]))}, indent=1) + "\n")
    # Address names an accepted function covers: its own row is renamed, a piece of it
    # becomes the member's public label there (without an extent) or goes.
    renamed = {}
    for (address, symbol), c in replaced.items():
        if not libmatch.ADDRESS_NAME.fullmatch(symbol):
            continue  # a named own row is resized below
        if address == c["va"]:
            renamed[(address, symbol)] = (c["symbol"], str(c["size"]))
            needed.pop(c["symbol"], None)
        else:
            label = libmatch.interior_labels(c).get(address - c["va"])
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
