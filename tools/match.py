#!/usr/bin/env python3
"""Compare the symbol inventory to retail, using exact bytes and objdiff-cli."""
import argparse
import json
import math
from pathlib import Path
import re
import subprocess
import sys

if __package__:
    from . import linkorder
    from .decomp import badges, diffclass, fingerprint, idiomscan
    from .lib import (ROOT, TOOLCHAIN, DefinitionIndex, address_namer, bindings_for, compiled_objects, dependency_files, covered_bytes,
                      digest, external_symbols, load_code_groups, prepare_code_group_objects, library_objects, load_symbols, mapping_progress, number, object_path, project, retail, section_mapping_progress, sha256, toolchain_pins)
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from tools import linkorder
    from tools.decomp import badges, diffclass, fingerprint, idiomscan
    from tools.lib import (ROOT, TOOLCHAIN, DefinitionIndex, address_namer, bindings_for, compiled_objects, dependency_files, covered_bytes,
                     digest, external_symbols, load_code_groups, prepare_code_group_objects, library_objects, load_symbols, mapping_progress, number, object_path, project, retail, section_mapping_progress, sha256, toolchain_pins)
from compare import recorded  # noqa: E402
from compare.binary import COFF, ObjectAnalysis, PreparedBindings, compare_data, relocate_function, write_function  # noqa: E402
from compare.coverage import (code_name_progress, data_padding_runs, data_storage, objdiff_percent,  # noqa: E402
                              objdiff_progress, padding_runs, progress, reproduced_data, text_coverage)
from report.matching import write_committed  # noqa: E402
from vc8 import setup  # noqa: E402

OUT = ROOT / "build/objdiff"
HASHES = "config/retail-hashes.csv"


def record_hashes(pe, records):
    """Store the hash of the original's bytes of every mapped symbol, for tools/matchcheck.py."""
    recorded.record(ROOT / HASHES, pe, [(r["address"], r["size"]) for r in records if r["address"] is not None and r["size"]])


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
    pin = toolchain_pins(ROOT)["objdiff"]
    path = ROOT / "build/tools/bin/objdiff-cli"
    if setup.changed(pin, path.parent):
        raise ValueError("Missing or changed objdiff-cli; run make setup")
    return path, pin


ADDRESS_NAME = re.compile(r"_?fun_[0-9a-f]{8}")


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


def brief_percent(value):
    """A percentage for a README sentence: two decimals, cut off, so that the text never says more than
    the badge."""
    return f"{math.floor(value * 100 + 1e-9) / 100:.2f}%"


def render_badges(stats, content):
    """The README text with its badge blocks for `stats`, and {repository path: SVG text}.

    The matching block is the headline badges: fuzzy, exact and whole exe match. The mapping block is a folded
    section for interested readers: what these numbers mean, the function count, and what is identified.
    A sentence or a part of one is left out when the report does not carry its numbers.
    """
    exact = next(field for field in ("exact_match_percent", "matching_with_padding_percent", "matching_percent")
                 if field in stats)
    shown = [badges.percent("fuzzy-code-match", "fuzzy match", stats["fuzzy_coverage_percent"]),
             badges.percent("exact", "exact match", stats[exact])]
    if "executable_match_percent" in stats:
        shown.append(badges.percent("executable", "whole exe match", stats["executable_match_percent"]))

    libraries = " (linked libraries included)" if stats.get("library_functions") else ""
    meanings = [
        "*Fuzzy match*: the share of all code, by size, that lines up with the original. A function that "
        "differs counts for the part that matches.",
        f"*Exact match*: the share of all code, by size, in byte-identical functions{libraries}. One differing "
        "instruction makes a whole function not exact."]
    if "executable_match_percent" in stats:
        meanings.append("*Whole exe match*: the share of the whole executable file that is the same as the original, byte for "
                        "byte at the same place. An address inside the code counts as different until the code or data it "
                        "points to stands where the original has it. Only the time of the build is left out.")
    sections = [("The badges", meanings)]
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
    table = ("<details>\n<summary>What the numbers mean, and more detail</summary>\n\n"
             + "".join(f"**{title}**\n\n" + "".join(f"- {line}\n" for line in lines) + "\n"
                       for title, lines in sections)
             + "How each number is counted, and every byte not yet covered: "
             "[docs/mapping/status.md](docs/mapping/status.md).\n\n</details>\n")
    content = badges.replace(content, "matching-badge", badges.images(shown))
    return badges.replace(content, "mapping-badge", table), badges.files(shown)


def update_badge(stats):
    """Rewrite the README badge blocks and the badge SVGs from matching.json progress."""
    content, svgs = render_badges(stats, (ROOT / "README.md").read_text())
    badges.write(ROOT, {"README.md": content, **svgs})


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
    inputs = [ROOT / "Makefile", ROOT / TOOLCHAIN, *sorted((ROOT / "src").rglob("*.h")),
              *sorted((ROOT / "config").glob("*")),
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


def refresh(path=None):
    """Re-record the input, object and member-proof hashes in build/objdiff/summary.json for objects that
    kept their code, data and relocations (tools/proof.py checks that first); every comparison result
    stays as it is. matching.json carries none of these hashes; only a new link order changes it, in the
    layout numbers."""
    path = Path(path or OUT / "summary.json")
    config = project()
    record_hashes(retail(config["target"]), load_symbols())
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
    layout = linkorder.layout_progress(report["functions"], retail(config["target"]).data)
    if any(report["progress"].get(field) != value for field, value in layout.items()):
        report["progress"].update(layout)
        write_committed(ROOT / "matching.json", report)
        update_badge(report["progress"])
    result["progress"] = report["progress"]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(result, indent=2) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true", help="Update matching.json and the README badges")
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
    if args.update:
        record_hashes(pe, records)
    cli, cli_pin = objdiff()
    OUT.mkdir(parents=True, exist_ok=True)
    # Per-function analysis keyed by (address, target bytes, relocated base bytes): an unchanged
    # function's comparison objects are not rewritten and capstone does not run on it again, so a
    # rebuild that changes few objects is checked in seconds. The analysis is deterministic for given
    # bytes, so the cache only depends on the pinned tool versions. An entry also vouches for the
    # comparison objects on disk: whoever rewrites them must store the cache (stored_comparisons); the
    # format number retires caches written before --function runs did that.
    cache_path = OUT / "comparison-cache.json"
    cache_key = f"3|{cli_pin.get('version')}"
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
    objects = {unit: ObjectAnalysis(obj) if type(obj) is COFF else obj for unit, obj in objects.items()}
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
    name_of = fingerprint.shower(address_namer(records))
    image = range(number(target["image_base"]), number(target["image_base"]) + number(target["image_size"]))
    # Normalise the bindings once, not on every relocation.
    prepared = PreparedBindings(bindings)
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
                    row.update(fingerprint.fields(*(fingerprint.linked(code, va, image) for code in (original, base)), name_of))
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
              "compiler": toolchain_pins(ROOT)["msvc8"]["version"],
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
            committed = json.loads((ROOT / "matching.json").read_text())["progress"]  # Stays without Wine.
            result["progress"].update({k: v for k, v in committed.items() if k.startswith("executable_")})
            result["progress"].update(linkorder.layout_progress(functions, pe.data))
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
        result["progress"].update(code_name_progress(records, target, ADDRESS_NAME))
        classes, disagreements = reproduced_inputs(records, member_ranges,
                                                   [(run["address"], run["size"]) for run in data_padding], data,
                                                   linked=args.update)
        result["progress"].update(reproduced_data(data_storage(pe.sections, number(target["image_base"])), classes, REPRODUCED_CLASSES))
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
        if "executable_match_percent" in stats:
            print(f"Whole exe match: {stats['executable_matched_bytes']}/{stats['executable_bytes']} bytes "
                  f"({stats['executable_match_percent']:.3f}%, without the build time)")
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
