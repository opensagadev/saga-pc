#!/usr/bin/env python3
"""Ceilings and report counters of the source scans and the compiler warnings.

Each budget file names two kinds of counter:

    "ceilings"  a form the source rules ban or discourage; a count above its value fails the check
    "report"    a count that rises with ordinary porting work; printed by `make stats`, never fails

    config/oddscan-budget.json      tools/scan/oddscan.py --check      oddity classes (docs/codebase/cleanup.md)
    config/declscan-budget.json     tools/scan/declscan.py --check     unit declaration classes A-E
    config/castscan-budget.json     tools/scan/castscan.py --check     explicit casts per cause class
    config/literalscan-budget.json  tools/scan/literalscan.py --check  constants that only name their literal
    config/standalone-budget.json   tools/scan/standalone.py --check   module headers that do not compile alone
    config/warning-budget.json      tools/msvcwarn.py --check          MSVC warning codes per build kind

A counter in neither section is a ceiling of 0. Raising a ceiling means editing its value in the pull
request. Each tool's `--write-budget` lowers the ceilings to the current counts (it never raises one).
Each check records its counts in build/stats/; `--stats` (make stats) prints them all.

    python3 tools/scan/budget.py --stats
"""
import argparse
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
STATS = ROOT / "build/stats"
# Recorded tool name -> (budget file, section of the ceilings or None).
TOOLS = {
    "oddscan": ("config/oddscan-budget.json", None),
    "declscan": ("config/declscan-budget.json", None),
    "castscan": ("config/castscan-budget.json", None),
    "literalscan": ("config/literalscan-budget.json", None),
    "standalone": ("config/standalone-budget.json", None),
    "msvcwarn-Matching": ("config/warning-budget.json", "Matching"),
    "msvcwarn-Debug": ("config/warning-budget.json", "Debug"),
}


def load(path):
    """A budget file: {"ceilings": {key: value}, "report": [key, ...]}; {} when there is none."""
    path = Path(path)
    return json.loads(path.read_text()) if path.is_file() else {}


def section(whole, kind):
    """The budget of one build kind of config/warning-budget.json."""
    return {"ceilings": whole.get("ceilings", {}).get(kind, {}), "report": whole.get("report", [])}


def compare(counts, budget):
    """(over, under): ceilings exceeded (a counter in neither section has ceiling 0), and ceilings above
    their count. Report counters are left out."""
    ceilings, report = budget.get("ceilings", {}), set(budget.get("report", []))
    over, under = [], []
    for key in sorted(set(counts) | set(ceilings)):
        if key in report:
            continue
        count, allowed = counts.get(key, 0), ceilings.get(key)
        if count > (allowed or 0):
            over.append((key, count, allowed))
        elif allowed is not None and count < allowed:
            under.append((key, count, allowed))
    return over, under


def lowered(budget, counts):
    """The budget with every ceiling lowered to its count; without a budget every count becomes a ceiling."""
    if not budget:
        return {"ceilings": dict(counts), "report": []}
    ceilings = {key: min(value, counts.get(key, 0)) for key, value in budget.get("ceilings", {}).items()}
    return {"ceilings": ceilings, "report": list(budget.get("report", []))}


def write(path, budget):
    Path(path).write_text(json.dumps(budget, indent=2) + "\n")


def record(tool, counts, directory=None):
    """Keep the counts of the last check for `--stats`."""
    directory = Path(directory or STATS)
    directory.mkdir(parents=True, exist_ok=True)
    (directory / f"{tool}.json").write_text(json.dumps(counts, indent=1) + "\n")


def check(tool, counts, budget, command, name=None, directory=None):
    """Record the counts, print the comparison; returns (exit status, over)."""
    record(name or tool, counts, directory)
    over, under = compare(counts, budget)
    for key, count, allowed in under:
        print(f"{tool}: {key} is {count}, below its ceiling {allowed}")
    if under:
        print(f"{tool}: {len(under)} ceilings can be lowered: {command}")
    for key, count, allowed in over:
        print(f"{tool}: {key} has {count}, ceiling {allowed if allowed is not None else 'none (0)'}",
              file=sys.stderr)
    return (1 if over else 0), over


def stats(root=ROOT, directory=None):
    """Print every counter of every tool: count, kind and ceiling. Never fails."""
    directory = Path(directory or root / "build/stats")
    print(f"{'tool':18} {'counter':24} {'kind':7} {'count':>6} {'ceiling':>7}")
    missing = []
    for tool, (path, kind) in TOOLS.items():
        whole = load(root / path)
        budget = section(whole, kind) if kind else whole
        recorded = directory / f"{tool}.json"
        counts = json.loads(recorded.read_text()) if recorded.is_file() else None
        if counts is None:
            missing.append(tool)
        ceilings, report = budget.get("ceilings", {}), budget.get("report", [])
        keys = list(ceilings) + [k for k in report if k not in ceilings]
        keys += sorted(k for k in (counts or {}) if k not in keys)
        for key in keys:
            count = "-" if counts is None else counts.get(key, 0)
            if key in report:
                kind_name, limit, mark = "report", "", ""
            else:
                kind_name, limit = "ceiling", ceilings.get(key, 0)
                mark = "  OVER" if counts is not None and count > limit else ""
            print(f"{tool:18} {key:24} {kind_name:7} {count:>6} {limit:>7}{mark}")
    if missing:
        print(f"stats: not run yet: {', '.join(missing)} (make check-scans and make check-warnings record them)")
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--stats", action="store_true", help="print all counters of the last checks")
    args = parser.parse_args(argv)
    if args.stats:
        return stats()
    parser.print_help()
    return 0


if __name__ == "__main__":
    sys.exit(main())
