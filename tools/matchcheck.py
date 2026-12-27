#!/usr/bin/env python3
"""Check that matching.json tells the truth about this build, without the original executable (`make check`).

Compares every compiled function and data symbol with the hash of the original's bytes in
config/retail-hashes.csv (tools/match.py --update writes it) and fails when an exact match of matching.json is
none, or the reverse. What matching.json lost against main is the matching report's job.

    python3 tools/matchcheck.py                 # after make build
    python3 tools/matchcheck.py --base OLD.csv  # also fail when a hash of OLD.csv was altered
"""
import argparse
import json
from pathlib import Path
import sys

if __package__:
    from .decomp import linkorder
    from .candidate_only import load as load_candidate_only
    from .lib import (ROOT, DefinitionIndex, bindings_for, compiled_objects, library_objects, load_code_groups,
                      load_symbols, number, prepare_code_group_objects, project)
    from .match import HASHES, linked_first
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from tools.decomp import linkorder
    from tools.candidate_only import load as load_candidate_only
    from tools.lib import (ROOT, DefinitionIndex, bindings_for, compiled_objects, library_objects, load_code_groups,
                           load_symbols, number, prepare_code_group_objects, project)
    from tools.match import HASHES, linked_first
from compare import recorded  # noqa: E402
from compare.binary import COFF, ObjectAnalysis, PreparedBindings, compared_data, relocate_function  # noqa: E402

UNCOMPARED = "uncompared candidate-only relocations"


def statuses(records, index, hashes, candidate_only=None, keys=()):
    """{(address, symbol): status} of every mapped symbol with a size that a compiled or library object defines,
    in the words of matching.json. A size without a recorded hash has the status "no hash"."""
    bindings = bindings_for(records)
    prepared = PreparedBindings(bindings)
    result = {}
    for record in records:
        symbol, address, size = record["symbol"], record["address"], record["size"]
        definitions = index.definitions_for(symbol) if address is not None and size else []
        # The entry points inside a code group are compared as part of it.
        if not definitions or any(obj.code_component(symbol) is not None for _, obj in definitions):
            continue
        function = index.kinds_for(symbol) == {True}

        def extract(obj):
            return (obj.extract_function if function else obj.extract_data)(symbol)

        expected = hashes.get((address, size))
        if expected is None:
            status = "no hash"
        elif candidate_only is not None and any(
                candidate_only.uncompared_references(unit, obj, extract(obj), address, bindings)
                for unit, obj in definitions):
            status = UNCOMPARED
        else:
            # The linker keeps one copy of a function; of data every copy counts, as in tools/match.py.
            compared = linked_first(definitions, keys)[:1] if function else definitions
            ours = [(relocate_function if function else compared_data)(
                obj, symbol, address, *(() if function else (size,)), prepared)[0] for _, obj in compared]
            status = "exact" if all(recorded.digest(code) == expected for code in ours) else "different"
        result[address, symbol] = status
    return result


def disagreements(report, found):
    """[(address, symbol, status in matching.json, status of this build)] where the two differ."""
    told = {(number(row["address"]), row["symbol"]): row["status"] for row in report["functions"] + report["data"]}
    # A name without a definition is "not implemented" and one without a size "unknown size" in the report.
    both = {key: found.get(key, "not implemented") for key, status in told.items() if status != "unknown size"} | found
    return [(*key, told.get(key, "missing"), status) for key, status in sorted(both.items())
            if told.get(key) != status]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--base", type=Path, help="an older config/retail-hashes.csv whose hashes must be unchanged")
    args = parser.parse_args()
    hashes = recorded.load(ROOT / HASHES)
    if args.base:
        old = recorded.load(args.base)
        if altered := recorded.altered(old, hashes):
            for address, size in altered[:20]:
                print(f"  altered hash 0x{address:08x} ({size} bytes)")
            raise ValueError(f"{len(altered)} hashes of the original changed; its bytes never do")
        print(f"{len(hashes.keys() - old.keys())} hashes of the original are new, "
              f"{len(old.keys() - hashes.keys())} removed, none altered. Only the original can confirm the new ones.")
    config, records = project(), load_symbols()
    objects = compiled_objects()
    candidate_only = load_candidate_only(config, objects, records)
    objects = prepare_code_group_objects(objects, load_code_groups(config), records)
    objects = {unit: ObjectAnalysis(obj) if type(obj) is COFF else obj for unit, obj in objects.items()}
    index = DefinitionIndex(objects)
    for unit, (obj, names) in library_objects().items():
        index.add_library(unit, obj, names)
    found = statuses(records, index, hashes, candidate_only, linkorder.source_keys())
    wrong = disagreements(json.loads((ROOT / "matching.json").read_text()), found)
    for address, symbol, told, status in wrong[:50]:
        print(f"  0x{address:08x} {symbol}: {told} in matching.json, {status} in this build")
    if wrong:
        raise ValueError(f"{len(wrong)} symbols differ from matching.json; run make match and commit what it writes")
    print(f"matching.json agrees with this build: {sum(status == 'exact' for status in found.values())} of "
          f"{len(found)} compiled symbols are exact.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        print(f"matchcheck: {error}", file=sys.stderr)
        sys.exit(1)
