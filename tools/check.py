#!/usr/bin/env python3
"""Check project inputs and compiled symbol coverage without the retail EXE."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys

if __package__:
    from .lib import ROOT, bindings_for, compiled_objects, dependency_files, load_code_groups, prepare_code_group_objects, load_json, load_symbols, map_errors, number, own_files, project, retail
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from tools.lib import ROOT, bindings_for, compiled_objects, dependency_files, load_code_groups, prepare_code_group_objects, load_json, load_symbols, map_errors, number, own_files, project, retail
from compare.binary import ObjectAnalysis, PreparedBindings, relocate_data, relocate_function  # noqa: E402


def compiler_label_inside_mapped_function(obj, symbol, definitions, rows_by_name):
    """A compiler jump-table label within a mapped function is not standalone data."""
    if (symbol["storage_class"] != 3 or not re.fullmatch(r"\$LN\d+", symbol["name"])
            or symbol["section"] <= 0):
        return False
    section = obj.sections[symbol["section"] - 1]
    if not section["characteristics"] & 0x20:
        return False
    for function in obj.complete_code_owners(symbol["section"]):
        if len(definitions.get(function["name"], [])) != 1:
            continue
        if (function["section"] != symbol["section"] or not function["type"] & 0x20
                or function["name"] not in rows_by_name):
            continue
        extent = obj.extract_function(function["name"])
        if extent["offset"] <= symbol["value"] < extent["offset"] + extent["size"]:
            return True
    return False


def check_objects(objects, records, target, code_groups=(), candidate_only=None):
    """Require every compiled function/data definition to have one usable map row.

    Unimplemented inventory entries and different rebuilt sizes are allowed.
    This proves mapping/relocation coverage only, never matching against retail.
    """
    errors = map_errors(records, target)
    objects = prepare_code_group_objects(objects, code_groups, records)
    rows_by_name = {}
    inlined_names = set()
    for row in records:
        if row["address"] is None:
            inlined_names.add(row["symbol"])
            continue
        rows_by_name.setdefault(row["symbol"], []).append(row)
    bindings = bindings_for(records)
    prepared_bindings = PreparedBindings(bindings)
    text_start = number(target["text_va"])
    text_end = text_start + number(target["text_size"])
    kinds = {}
    result = {"objects": len(objects), "functions": 0, "data": 0, "size_differences": []}
    for unit, obj in sorted(objects.items()):
        definitions = {}
        try:
            obj = obj if isinstance(obj, ObjectAnalysis) else ObjectAnalysis(obj)
            for symbol in obj.defined_symbols():
                definitions.setdefault(symbol["name"], []).append(symbol)
        except ValueError as error:
            errors.append(f"{unit}: {error}")
            continue
        if unit == "src/externals.c" and definitions:
            errors.append("src/externals.c must contain declarations only; no function or data definitions")
        for name, symbols in sorted(definitions.items()):
            context = f"{unit}: {name!r}"
            if len(symbols) != 1:
                # MSVC reuses $LN jump-table labels across separate functions.
                # They are local implementation details only when every copy
                # falls inside a mapped function's complete compiled extent.
                if (re.fullmatch(r"\$LN\d+", name) and
                        all(compiler_label_inside_mapped_function(obj, symbol, definitions, rows_by_name)
                            for symbol in symbols)):
                    continue
                errors.append(f"{context}: ambiguous COFF name ({len(symbols)} definitions); "
                              "give distinct objects distinct reconstruction names")
                continue
            symbol = symbols[0]
            if compiler_label_inside_mapped_function(obj, symbol, definitions, rows_by_name):
                continue
            kind = "function" if symbol["type"] & 0x20 else "data"
            if name.startswith(("__imp_", "_saga_import_")):
                errors.append(f"{context}: imported address slots must remain external declarations")
            kinds.setdefault(name, []).append((unit, kind))
            rows = rows_by_name.get(name, [])
            if not rows and candidate_only is not None and candidate_only.contains(unit, symbol):
                result.setdefault("candidate_only", []).append({"unit": unit, "symbol": name, "kind": kind})
                continue
            if not rows:
                if name in inlined_names:
                    errors.append(f"{context}: compiled standalone definition has only an inlined mapping; "
                                  "no standalone original address is established. Keep the code in its "
                                  "caller, or recover a standalone address and size in config/symbols.csv")
                else:
                    errors.append(f"{context}: missing {kind} mapping; add its original address, "
                                  "size and type to config/symbols.csv")
                continue
            if len(rows) != 1:
                addresses = ", ".join(f"{r['address']:#010x}" for r in rows)
                errors.append(f"{context}: ambiguous original mapping ({addresses}); "
                              "use distinct reconstruction names")
                continue
            row = rows[0]
            component = obj.code_component(name)
            if component is not None:
                if row["size"] is not None or row["address"] != component["address"]:
                    errors.append(f"{context}: invalid internal EH point mapping")
                else:
                    result.setdefault("code_components", []).append({"unit": unit, "symbol": name,
                                                                     **component})
                continue
            if row["size"] is None and kind == "function":
                errors.append(f"{context}: compiled definition has unknown original size; "
                              "recover its complete extent in config/symbols.csv")
                continue
            if kind == "function" and not text_start <= row["address"] < text_end:
                errors.append(f"{context}: function address {row['address']:#010x} "
                              "is outside original .text")
                continue
            try:
                extract = obj.extract_function if kind == "function" else obj.extract_data
                definition = extract(name)
                references = (candidate_only.uncompared_references(unit, obj, definition, row["address"], bindings)
                              if candidate_only is not None else [])
                classified = {(r["offset"], r["symbol_index"]) for r in references}
                missing = []
                for rel in definition["relocations"]:
                    if rel["type"] == 0:
                        continue
                    ref_name = rel["symbol"]
                    ref = obj.symbol_by_index[rel["symbol_index"]]
                    choices = rows_by_name.get(ref_name, [])
                    where = f"{context}+{rel['offset']:#x}"
                    if len(choices) > 1:
                        addresses = ", ".join(f"{r['address']:#010x}" for r in choices)
                        missing.append(f"{where}: ambiguous relocation mapping for "
                                       f"{ref_name!r} ({addresses})")
                    elif ref_name in inlined_names and not choices and ref["section"] == 0:
                        missing.append(f"{where}: relocation to inlined-only symbol {ref_name!r}; "
                                       "no standalone original address is established. Compare it as "
                                       "part of its caller, or recover a standalone mapping")
                    elif ((rel["offset"], rel["symbol_index"]) not in classified and
                          ref_name not in bindings and
                          ref["section"] not in (symbol["section"], -1) and
                          not (ref["storage_class"] == 6 and ref["type"] == 0
                               and ref_name.startswith("$LN") and ref["section"] > 0)):
                        missing.append(f"{where}: missing relocation mapping for {ref_name!r}; "
                                       "add its original address to config/symbols.csv")
                if missing:
                    errors.extend(missing)
                    continue
                relocate = relocate_function if kind == "function" else relocate_data
                # Cross-section compiler labels are resolved here by compare/binary.py,
                # which requires one mapped complete owner and an in-extent label.
                if references:
                    result.setdefault("candidate_only_references", []).append(
                        {"unit": unit, "symbol": name, "references": references})
                    rebuilt_size = definition["size"]
                else:
                    rebuilt, _ = relocate(obj, name, row["address"], prepared_bindings)
                    rebuilt_size = len(rebuilt)
            except ValueError as error:
                errors.append(f"{context}: {error}")
                continue
            result["functions" if kind == "function" else "data"] += 1
            if row["size"] is not None and rebuilt_size != row["size"]:
                result["size_differences"].append({"unit": unit, "symbol": name,
                                                  "original": row["size"], "rebuilt": rebuilt_size})
    for name, definitions in sorted(kinds.items()):
        if len({kind for _, kind in definitions}) > 1:
            sites = ", ".join(f"{unit} ({kind})" for unit, kind in definitions)
            errors.append(f"{name!r}: inconsistent function/data definitions: {sites}")
    if errors:
        raise ValueError("Symbol/map checks failed:\n  - " + "\n  - ".join(dict.fromkeys(errors)))
    return result


def check_headers():
    headers = {p.relative_to(ROOT).as_posix() for p in (ROOT / "src").rglob("*.h")}
    # Private headers are limited to the reviewed native FMV and exact Debug support owners, and the precompiled
    # header of the shader units, whose functions nuinline.h defines too.
    allowed = {"src/externals.h", "src/debug/diagnostics.h", "src/debug/skin_trace.h",
               "src/debug/support.h",
               "src/nu2api/nu3d/shaderpch.h",
               "src/nu2api/pc_fmv_native.h"} | {
        path.relative_to(ROOT).as_posix() for path in dependency_files(ROOT)} | split_headers()
    if headers - allowed:
        raise ValueError("Project headers must be src/debug/diagnostics.h and optional src/externals.h "
                         "or one of the fetched libraries' own, native PC FMV ABI header "
                         "or the exact Debug skin-trace header, diagnostics header or support header, "
                         f"or a header listed in {HEADER_LIST}; unexpected: "
                         + ", ".join(sorted(headers - allowed)[:10]))


HEADER_LIST = "config/headers.txt"

# Project headers are `#pragma once` (first directive, after any file comment), never include guards.
PRAGMA_ONCE = re.compile(r"#[ \t]*pragma[ \t]+once[ \t]*")
GUARD_PAIR = re.compile(r"^[ \t]*#[ \t]*ifndef[ \t]+(\w+_H)[ \t]*\n[ \t]*#[ \t]*define[ \t]+\1[ \t]*$", re.MULTILINE)
DIRECTIVE = re.compile(r"^[ \t]*(#[^\n]*?)[ \t]*$", re.MULTILINE)


def header_guard_errors(path, text):
    """Why `text` (a header under src/) does not follow the `#pragma once` rule, or []."""
    errors = []
    directives = [re.sub(r"[ \t]+", " ", m.group(1)) for m in DIRECTIVE.finditer(text)]
    if not directives or not PRAGMA_ONCE.fullmatch(directives[0]):
        errors.append(f"{path}: the first directive must be #pragma once")
    for match in GUARD_PAIR.finditer(text):
        line = text.count("\n", 0, match.start()) + 1
        errors.append(f"{path}:{line}: include guard {match.group(1)}; use #pragma once")
    return errors


def check_header_guards(root=None):
    root = ROOT if root is None else root
    errors = []
    for path in own_files(root, ".h"):
        errors += header_guard_errors(path.relative_to(root).as_posix(), path.read_text(encoding="latin-1"))
    if errors:
        raise ValueError("Headers must use #pragma once:\n  - " + "\n  - ".join(errors))


def split_headers():
    """The module headers (docs/codebase/headers.md): the entries of config/headers.txt."""
    path = ROOT / HEADER_LIST
    if not path.is_file():
        return set()
    lines = (line.strip() for line in path.read_text(encoding="utf-8").splitlines())
    return {"src/" + line for line in lines if line and not line.startswith("#")}


def check_diagnostic_boundaries():
    """Allow diagnostics and the exact user-authorized Debug save-location block."""
    selector = re.compile(r"^\s*#\s*(?:if|ifdef|ifndef|elif|define|undef)\b[^\n]*\b(?:SAGA_DEBUG|SAGA_RUNTIME)\b",
                          re.MULTILINE)
    # The exact user-authorized save-location block; other behavior forks stay forbidden.
    save_exceptions = {
        'src/nu2api/nuwin32/windows.cpp': (
            (
                'extern "C" void PCOptionsBuildFolder(char *destination) {\n'
                '#ifdef SAGA_DEBUG\n'
                '    // The Debug build keeps its user files (saves, pcconfig.txt) next to the game data in the working directory.\n'
                '    destination[0] = 0;\n'
                '    return;\n'
                '#endif\n'
            ),
        ),
    }
    for path in own_files(ROOT, ".c", ".cpp", ".h"):
        if path == ROOT / "src/debug/diagnostics.h":
            continue
        text = path.read_text(encoding="latin-1")
        for block in save_exceptions.get(path.relative_to(ROOT).as_posix(), ()):
            text = text.replace(block, "", 1)
        if selector.search(text):
            raise ValueError(f"Build-kind conditionals are diagnostics-only: {path.relative_to(ROOT)}")


def source_files(headers=False):
    suffixes = {".c", ".cpp", ".h", ".inc"} if headers else {".c", ".cpp"}
    paths = [*own_files(ROOT, *suffixes), *dependency_files(ROOT)]
    return sorted(path.relative_to(ROOT).as_posix() for path in paths if path.suffix in suffixes)


def check_unit_table():
    """config/units.csv names and boundaries follow config/layout-target.csv."""
    from tools.mapping import layoutscan  # noqa: PLC0415
    unitmap = layoutscan.unitmap()
    layout = ROOT / unitmap.LAYOUT
    if not layout.is_file():
        return  # synthetic trees without the layout table
    errors = unitmap.check(layout, ROOT / unitmap.UNITS)
    if errors:
        raise ValueError("config/units.csv is stale against config/layout-target.csv "
                         "(run python3 tools/mapping/layoutscan.py --units):\n  - " + "\n  - ".join(errors[:20]))


def check_badges():
    """README badge blocks and docs/badges/*.svg follow matching.json's progress."""
    import decomp  # noqa: F401, PLC0415 (tells the shared tools about this game)
    from report import badges  # noqa: PLC0415
    from progress import BESIDE_BADGES  # noqa: PLC0415  (tools/decomp-tools/decomp.py progress)
    from report import readme as numbers  # noqa: PLC0415
    report, readme = ROOT / "matching.json", ROOT / "README.md"
    if not report.is_file() or not readme.is_file():
        return  # synthetic trees
    if stale := badges.stale(ROOT, numbers.files(readme.read_text(), load_json(report)["progress"], BESIDE_BADGES)):
        raise ValueError("The numbers are stale against matching.json (make proof writes them): " + ", ".join(stale))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--inspect", action="store_true", help="Inspect the optional local retail executable")
    mode.add_argument("--objects", action="store_true", help="Check compiled symbols and relocations against the map")
    args = parser.parse_args()
    config = project()
    if args.inspect:
        pe = retail(config["target"])
        print(json.dumps(pe.inspect(), indent=2))
        return
    records = load_symbols()
    errors = map_errors(records, config["target"])
    if errors:
        raise ValueError("Symbol/map checks failed:\n  - " + "\n  - ".join(errors))
    check_headers()
    check_header_guards()
    check_diagnostic_boundaries()
    check_unit_table()
    check_badges()
    files = subprocess.check_output(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z"], cwd=ROOT).decode().split("\0")
    forbidden = {".exe", ".dll", ".obj", ".o", ".pdb", ".lib", ".zip", ".7z", ".dat", ".obb", ".apk"}
    for name in filter(None, files):
        path = Path(name)
        if (path.parts[0] == "build" or path.parts[:2] == ("src", "lib") or path.suffix.lower() in forbidden
                or (path.parts[0] == "res" and name != "res/README.md")):
            raise ValueError(f"Generated/proprietary input would enter Git: {name}")
        full = ROOT / path
        if full.is_file():
            with full.open("rb") as stream:
                if stream.read(4) in (b"\x7fELF", b"PK\x03\x04"):
                    raise ValueError(f"Unexpected binary/archive in source files: {name}")
            with full.open("rb") as stream:
                if stream.read(2) == b"MZ":
                    raise ValueError(f"Windows executable in source files: {name}")
    inlined = sum(row["address"] is None for row in records)
    print(f"Checked {len(records) - inlined} address mappings and {inlined} inlined symbols, "
          "source-header layout, the unit table and Git input boundaries.")
    if args.objects:
        objects = compiled_objects()
        from tools.candidate_only import load as load_candidate_only
        candidate_only = load_candidate_only(config, objects, records)
        result = check_objects(objects, records, config["target"], load_code_groups(config), candidate_only)
        if "data_members" in config:
            if __package__:
                from .data_members import evaluate_members
            else:
                from tools.data_members import evaluate_members
            members, _ = evaluate_members(config, objects, records, config["target"])
            print(f"Checked {len(members)} typed named data members; "
                  "these are not additional COFF definitions or relocation bindings.")
        print(f"Checked {result['functions']} function and {result['data']} data definitions "
              f"across {result['objects']} objects; all mappings and relocations resolve.")
        if result.get("code_components"):
            print(f"Checked {len(result['code_components'])} internal EH entry points as part "
                  "of their complete parent groups; no independent extents or byte credit.")
        if result["size_differences"]:
            print(f"{len(result['size_differences'])} rebuilt sizes differ from original extents "
                  "(allowed for work in progress; run local matching to compare bytes).")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"check: {error}", file=sys.stderr)
        sys.exit(1)
