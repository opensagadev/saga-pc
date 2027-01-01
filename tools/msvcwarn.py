#!/usr/bin/env python3
"""Hold the warnings of the compiler to a budget.

Compiles what changed, writes the distinct warnings with their files and counts to `build/warnings.json` (Matching) or
`build/Debug/warnings.json` (Debug), and fails when a code has more of them than config/warning-budget.json allows. A warning
in a header counts once, however many units include it.

    python3 tools/msvcwarn.py Matching                   # make check-warnings; BUILD_KIND=Debug for the Debug build
    python3 tools/msvcwarn.py Matching --write-budget    # lower the budget to the counts (make lower-warning-budget)
"""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import re
import sys

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

ROOT = Path(__file__).resolve().parents[1]
BUDGET = ROOT / "config/warning-budget.json"
REPORTS = {"Matching": ROOT / "build/warnings.json", "Debug": ROOT / "build/Debug/warnings.json"}
LOCATED = re.compile(r"^(?P<file>.+?)\((?P<line>\d+)\) ?: warning (?P<code>C\d{4}): ?(?P<text>.*?)\s*$")
UNLOCATED = re.compile(r"^(?P<file>cl|[^\s:]+) ?: (?:Command line )?warning (?P<code>[CD]\d{4}) ?: ?(?P<text>.*?)\s*$")


def relative(name, root=ROOT):
    """A compiler-printed path (`Z:\\...`, `z:\\...` or as given with -I) relative to the checkout."""
    path = name.replace("\\", "/")
    if re.match(r"^[A-Za-z]:/", path):
        path = path[2:]
    prefix = root.as_posix().rstrip("/") + "/"
    if path.lower().startswith(prefix.lower()):
        path = path[len(prefix):]
    return path


def parse(log, root=ROOT):
    """The compiler warnings in a cl.exe log, in order."""
    warnings = []
    for line in log.splitlines():
        match = LOCATED.match(line)
        if match:
            warnings.append({"code": match["code"], "file": relative(match["file"], root), "line": int(match["line"]),
                             "text": match["text"]})
            continue
        match = UNLOCATED.match(line)
        if match:
            warnings.append({"code": match["code"], "file": "", "line": 0, "text": match["text"]})
    return warnings


def compiled(kind):
    """{source file: what the compiler said about it}, of every file of that build."""
    import tools.lib  # noqa: F401, PLC0415 (finds the shared tools)
    import decomp  # noqa: F401, PLC0415 (tells them about this game)
    from annotated import matching  # noqa: PLC0415
    import match  # noqa: PLC0415
    import settings  # noqa: PLC0415
    sources = matching.sources()
    if kind != "Matching":
        build = settings.BUILDS[kind]
        sources += [match.SRC / name for name in build["sources"]]
        matching.use_build(kind, build["cflags"])
    matching.compile_all(sources)
    return {source.relative_to(ROOT).as_posix(): "\n".join(json.loads(matching.compile_tu(source).with_suffix(".d").read_text())[2])
            for source in sources}


def collect(logs, root=ROOT):
    """The distinct warnings in {unit: log}."""
    distinct = {}
    for unit, log in logs.items():
        for warning in parse(log, root):
            key = (warning["code"], warning["file"], warning["line"], warning["text"])
            distinct.setdefault(key, set()).add(unit)
    codes, files = Counter(), defaultdict(Counter)
    for code, file, _, _ in distinct:
        codes[code] += 1
        files[code][file or "(command line)"] += 1
    report = {
        "codes": dict(sorted(codes.items())),
        "files": {code: dict(counts.most_common()) for code, counts in sorted(files.items())},
        "warnings": [{"code": code, "file": file, "line": line, "text": text, "units": len(units)}
                     for (code, file, line, text), units in sorted(distinct.items())],
    }
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("kind", choices=sorted(REPORTS), help="build kind")
    parser.add_argument("--write-budget", action="store_true", help="lower the budget to the current counts")
    parser.add_argument("--budget", type=Path, default=BUDGET)
    args = parser.parse_args(argv)
    import tools.lib  # noqa: F401, PLC0415 (finds the shared tools)
    import decomp  # noqa: F401, PLC0415 (tells the shared tools about this game)
    from source import budget  # noqa: PLC0415
    report = collect(compiled(args.kind))
    REPORTS[args.kind].parent.mkdir(parents=True, exist_ok=True)
    REPORTS[args.kind].write_text(json.dumps(report, indent=1) + "\n")
    counts = report["codes"]
    whole = budget.load(args.budget)
    if args.write_budget:
        old = budget.section(whole, args.kind)
        new = budget.lowered(old if old["ceilings"] else {}, counts)
        whole.setdefault("ceilings", {})[args.kind] = new["ceilings"]
        whole.setdefault("report", [])
        budget.write(args.budget, whole)
        print(f"msvcwarn: {args.kind} ceilings {json.dumps(new['ceilings'])}")
        return 0
    status, over = budget.check(f"msvcwarn ({args.kind})", counts, budget.section(whole, args.kind),
                                "make lower-warning-budget" + (" BUILD_KIND=Debug" if args.kind == "Debug" else ""),
                                name=f"msvcwarn-{args.kind}")
    if over:
        for code, _, _ in over:
            files = ", ".join(f"{file} {count}" for file, count in list(report["files"][code].items())[:10])
            print(f"  {code}: {files}", file=sys.stderr)
        print(f"msvcwarn: new compiler warnings; all are listed in {REPORTS[args.kind].relative_to(ROOT)}",
              file=sys.stderr)
    else:
        summary = " ".join(f"{code}={count}" for code, count in counts.items())
        print(f"msvcwarn ({args.kind}): {sum(counts.values())} distinct warnings within budget ({summary})")
    return status


if __name__ == "__main__":
    sys.exit(main())
