#!/usr/bin/env python3
"""Prove the working tree in one command and print one verdict line (`make proof`).

Steps, each timed:
  build     make build (objects of removed units are pruned)
  identity  code, data, relocations and symbols of every object against the last proven build
            (build/proof/state.json, or after a rebase the state another worktree recorded for the same
            matching.json in SAGA_CACHE_DIR/proof); COFF timestamps and .debug$* sections are ignored, since
            line records move with comments and file names
  match     tools/match.py --update, only when some object differs; otherwise the report's input,
            object and member-proof hashes are refreshed (match.refresh)
  checks    the scans and the tool tests side by side with the match, then
            tools/check.py (it reads the report)
  sse_align tools/sse_align.py: globals of aligned SSE instructions are 16-aligned and declared so (also
            with --no-checks)
  smoke     only with --smoke or SAGA_SMOKE=1: tools/smoke.py starts the Debug build under Wine and checks
            that it reaches the title screen without a fault (skips without game data, a display or under CI)

The verdict compares matching.json with the committed one (HEAD): exact functions and data
gained and lost by address, and the reproduced-data bytes. Any loss fails. A lost function listed in
config/fragile-functions.txt (it reacts to the unit's symbol count, tools/decomp-tools/notes/symbol-ids.md) is printed
as "fragile lost" and fails too, unless --allow-fragile is given.

Over the functions that differ before and after, the verdict counts those whose structural distance
(tools/matching/fingerprint.py) fell and rose. A rise fails, unless --allow-structure is given; a fall of
the objdiff percent alone never fails and is printed as information. A function whose row in matching.json
changed (percent, structure or hints) and that still differs needs new `tried` or `lead` text in
config/functions-open.csv, also under the allow flags; when more than 40 (RECORD_LIMIT) changed at once
(a shared header or type change) only their count is printed. A passing run records the build as the new
proven state.

    python3 tools/proof.py                    # everything
    python3 tools/proof.py --no-tests         # skip the tool tests (about 100 s)
    python3 tools/proof.py --allow-fragile    # accept fragile losses (make proof ALLOW_FRAGILE=1)
    python3 tools/proof.py --allow-structure  # accept a rising distance (make proof ALLOW_STRUCTURE=1)
"""
import argparse
import contextlib
import fcntl
import hashlib
import json
import os
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

if __package__:
    from .lib import ROOT, compiled_objects, object_path
    from .matching.fingerprint import parse_open
else:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    from tools.lib import ROOT, compiled_objects, object_path
    from tools.matching.fingerprint import parse_open

STATE = ROOT / "build/proof/state.json"
FRAGILE = ROOT / "config/fragile-functions.txt"
OPEN = "config/functions-open.csv"
RECORD_LIMIT = 40
RECORD_DRIFT = 0.5  # percent points


def shared_states():
    """Proven states of every worktree (SAGA_CACHE_DIR/proof/<digest of matching.json>.json), or None."""
    shared = os.environ.get("SAGA_CACHE_DIR")
    return Path(shared) / "proof" if shared else None


def proven_state():
    """The proven state that matches the current matching.json: this worktree's, or after a rebase the one
    recorded by whichever worktree proved that report (the objects it was proven for)."""
    state = json.loads(STATE.read_text()) if STATE.is_file() else {}
    current = matching_digest()
    directory = shared_states()
    if state.get("matching") != current and current and directory is not None:
        try:
            shared = json.loads((directory / f"{current}.json").read_text())
        except (OSError, ValueError):
            shared = None
        if isinstance(shared, dict) and shared.get("matching") == current and isinstance(shared.get("objects"), dict):
            print("identity: matching.json was proven in another worktree; comparing with its objects")
            return shared
    return state


def record_state(digests):
    state = {"objects": digests, "matching": matching_digest()}
    text = json.dumps(state, indent=1) + "\n"
    STATE.parent.mkdir(parents=True, exist_ok=True)
    STATE.write_text(text)
    directory = shared_states()
    if directory is not None and state["matching"]:
        directory.mkdir(parents=True, exist_ok=True)
        partial = directory / f"{state['matching']}.json.{os.getpid()}.tmp"
        partial.write_text(text)
        os.replace(partial, directory / f"{state['matching']}.json")


def matching_digest():
    """sha256 of the committed report (matching.json), or None."""
    path = ROOT / "matching.json"
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None
CHECKS = [
    ("format", ["tools/check.py", "--format"]),
    ("oddscan", ["tools/decomp.py", "oddscan", "--check"]),
    ("declscan", ["tools/decomp.py", "declscan", "--check"]),
    ("castscan", ["tools/decomp.py", "castscan", "--check"]),
    ("literalscan", ["tools/decomp.py", "literalscan", "--check"]),
    ("floatlit", ["tools/decomp.py", "floatlit", "--check"]),
    ("layoutcheck", ["tools/decomp.py", "layoutcheck"]),
    ("standalone", ["tools/decomp.py", "standalone", "--check"]),
]
# The scans read sources through libclang; SAGA_CLANG_PYTHON names an interpreter whose libclang is the
# pinned version when the default one has another.
CLANG_SCANS = {"declscan", "castscan", "literalscan", "layoutcheck", "standalone"}


def wait_for_memory(minimum_gb=6, limit=600):
    """Wait (up to `limit` seconds) while less than `minimum_gb` of memory is available."""
    deadline = time.monotonic() + limit
    while time.monotonic() < deadline:
        try:
            for line in Path("/proc/meminfo").read_text().splitlines():
                if line.startswith("MemAvailable:"):
                    if int(line.split()[1]) >= minimum_gb * 1024 * 1024:
                        return
                    break
            else:
                return
        except OSError:
            return
        time.sleep(5)


@contextlib.contextmanager
def scan_lock(name):
    """libclang scans of several worktrees take turns on SAGA_SCAN_LOCK (one parse set in memory at a time)."""
    path = os.environ.get("SAGA_SCAN_LOCK")
    if name not in CLANG_SCANS or not path:
        yield
        return
    with open(path, "a") as handle:
        fcntl.flock(handle, fcntl.LOCK_EX)
        try:
            yield
        finally:
            fcntl.flock(handle, fcntl.LOCK_UN)


def checks_only(args):
    """Scans and tool tests of the working tree, no build or match: run before taking the shared push lock."""
    logs = ROOT / "build/proof"
    logs.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, PYTHONPATH=os.pathsep.join(filter(None, [str(ROOT / "tools/tests"), str(ROOT / "tools"), str(ROOT),
                                                                 os.environ.get("PYTHONPATH")])))
    failures, total = [], time.monotonic()
    for name, command in [("check", ["tools/check.py"])] + CHECKS + ([] if args.no_tests else test_groups()):
        wait_for_memory()
        python = os.environ.get("SAGA_CLANG_PYTHON", sys.executable) if name in CLANG_SCANS else sys.executable
        begin = time.monotonic()
        with open(logs / f"{name}.log", "w") as out, scan_lock(name):
            code = subprocess.run([python, *command], cwd=ROOT, stdout=out, stderr=subprocess.STDOUT, env=env).returncode
        print(f"  {name:12} {time.monotonic() - begin:7.1f} s{'  FAILED' if code else ''}")
        if code:
            failures.append(name)
    print(f"checks: {'PASS' if not failures else 'FAIL'}; {time.monotonic() - total:.0f} s"
          + (f"; failed: {', '.join(failures)}" if failures else ""))
    return 1 if failures else 0


def test_groups(count=2):
    """The tool tests in `count` groups of about equal size, run side by side."""
    files = sorted((ROOT / "tools/tests").glob("test_*.py"), key=lambda p: -p.stat().st_size)
    groups = [[] for _ in range(count)]
    sizes = [0] * count
    for path in files:
        i = sizes.index(min(sizes))
        groups[i].append(path.stem)  # imported the way `discover -s tools/tests` imports them
        sizes[i] += path.stat().st_size
    return [(f"tests{i + 1}", ["-m", "unittest", *group]) for i, group in enumerate(groups) if group]


def code_digest(path):
    """Digest of an object's code, data, relocations and symbols; timestamp and debug sections left out."""
    b = Path(path).read_bytes()
    nsec, _, symptr, nsym, opt = struct.unpack_from("<HIIIH", b, 2)
    strtab = symptr + nsym * 18

    def string(offset):
        return b[strtab + offset:b.index(b"\0", strtab + offset)]

    h, debug = hashlib.sha256(), set()
    for i in range(nsec):
        o = 20 + opt + 40 * i
        name = b[o:o + 8].rstrip(b"\0")
        if name.startswith(b"/"):
            name = string(int(name[1:]))
        size, raw, rel, _, nrel, _, flags = struct.unpack_from("<IIIIHHI", b, o + 16)
        if name.startswith(b".debug"):
            debug.add(i + 1)
            h.update(b"debug\0")
            continue
        h.update(name + b"\0" + struct.pack("<II", flags, size))
        h.update(b[raw:raw + size] if raw else b"")
        h.update(b[rel:rel + 10 * nrel])
    i = 0
    while i < nsym:
        o = symptr + 18 * i
        raw_name = b[o:o + 8]
        name = string(struct.unpack_from("<I", raw_name, 4)[0]) if raw_name[:4] == b"\0\0\0\0" else raw_name.rstrip(b"\0")
        value, section, typ, cls, naux = struct.unpack_from("<IhHBB", b, o + 8)
        h.update(name + b"\0" + struct.pack("<IhHBB", value, section, typ, cls, naux))
        if section not in debug:
            h.update(b[o + 18:o + 18 + 18 * naux])
        i += 1 + naux
    return h.hexdigest()


def object_digests():
    return {object_path(unit).relative_to(ROOT).as_posix(): code_digest(object_path(unit))
            for unit in sorted(compiled_objects())}


def fragile_names(path=None):
    """Entries of config/fragile-functions.txt: one linker symbol or display name per line, # comments."""
    path = Path(path or FRAGILE)
    if not path.is_file():
        return set()
    return {line.split("#")[0].strip() for line in path.read_text().splitlines()} - {""}


def exact(report, kind):
    return {r["address"]: r for r in report.get(kind, []) if r.get("status") == "exact"}


def merged(row, rows):
    """Whether a row's bytes lie inside a larger exact row: an array that took in the filler behind it."""
    start, size = int(row["address"], 16), row.get("target_size") or 0
    return size > 0 and any(int(r["address"], 16) <= start and start + size <= int(r["address"], 16) + (r.get("target_size") or 0)
                            for r in rows)


def verdict(before, after):
    """(lost, fragile lost, summary): losses that fail, and lost functions on the fragile list."""
    fragile = fragile_names()
    parts, lost_real, lost_fragile = [], 0, 0
    for kind in ("functions", "data"):
        old, new = exact(before, kind), exact(after, kind)
        lost, gained = sorted(set(old) - set(new)), sorted(set(new) - set(old))
        if kind == "data":
            for a in [a for a in lost if merged(old[a], new.values())]:
                lost.remove(a)
                print(f"  merged data {a} {old[a]['name']}")
        flips = [a for a in lost if kind == "functions" and {old[a]["name"], old[a].get("symbol")} & fragile]
        real = [a for a in lost if a not in flips]
        lost_real += len(real)
        lost_fragile += len(flips)
        text = f"{kind} {len(old)}->{len(new)} (+{len(gained)} -{len(real)}"
        text += f", {len(flips)} fragile lost)" if flips else ")"
        parts.append(text)
        for a in real:
            print(f"  LOST {kind[:-1]} {a} {old[a]['name']}")
        for a in flips:
            print(f"fragile lost: {old[a]['name']} {a} (config/fragile-functions.txt; --allow-fragile accepts it)")
        for a in gained:
            print(f"  gained {kind[:-1]} {a} {new[a]['name']}")
    for key, label in (("reproduced_file_backed_data_bytes", "file data"), ("reproduced_zero_fill_data_bytes", "bss")):
        old, new = before.get("progress", {}).get(key), after.get("progress", {}).get(key)
        if old is not None:
            parts.append(f"{label} {old}->{new} bytes")
            if new is not None and new < old:
                lost_real += 1
                print(f"  LOST {label}: {old - new} bytes")
    return lost_real, lost_fragile, "; ".join(parts)


def still_different(before, after):
    """[(old row, new row)] of the functions that differ in both reports, by address."""
    old = {r["address"]: r for r in before.get("functions", []) if r.get("status") == "different"}
    return [(old[r["address"]], r) for r in after.get("functions", [])
            if r.get("status") == "different" and r["address"] in old]


def structure_verdict(before, after):
    """(functions whose structural distance rose, summary): over functions that differ before and after."""
    closer = worse = higher = lower = 0
    for old, new in still_different(before, after):
        p0, p1 = old.get("objdiff_percent"), new.get("objdiff_percent")
        if p0 is not None and p1 is not None:
            higher += p1 > p0
            lower += p1 < p0
        if "structure" not in old or "structure" not in new:
            continue
        d0, d1 = old["structure"]["distance"], new["structure"]["distance"]
        closer += d1 < d0
        if d1 > d0:
            worse += 1
            percent = f", objdiff {p0:.2f}->{p1:.2f}%" if p0 is not None and p1 is not None else ""
            print(f"structure worse: {new['name']} {new['address']} distance {d0}->{d1}{percent}"
                  " (--allow-structure accepts it)")
    return worse, f"structure {closer} closer, {worse} worse; objdiff percent {higher} up, {lower} down"


def record_verdict(before, after, open_before, open_after):
    """(functions without new text in config/functions-open.csv, summary): every function that still
    differs and whose structure changed, or whose percent moved by more than RECORD_DRIFT points, needs
    new `tried` or `lead` text, unless more than RECORD_LIMIT changed at once. Hints alone do not count:
    they change when a callee is renamed. A smaller percent drift with the same structure is what a
    shared header change does to functions nobody worked on."""
    def moved(old, new):
        if old.get("structure") != new.get("structure"):
            return True
        return abs((old.get("objdiff_percent") or 0.0) - (new.get("objdiff_percent") or 0.0)) > RECORD_DRIFT

    changed = [new for old, new in still_different(before, after) if moved(old, new)]
    if len(changed) > RECORD_LIMIT:
        print(f"record: {len(changed)} differing functions changed at once (shared header or type change); "
              "no per-function record required")
        return 0, f"{len(changed)} changed, record not required"

    def text(rows, address):
        row = rows.get(address, {})
        return row.get("tried") or "", row.get("lead") or ""
    missing = [row for row in changed if text(open_before, row["address"]) == text(open_after, row["address"])]
    for row in missing:
        print(f"record missing: {row['name']} {row['address']} changed; update {OPEN} (tried, lead)")
    return len(missing), f"{len(changed)} changed, {len(missing)} without record"


def committed_text(path):
    """A file's text at HEAD, or "" when HEAD has none."""
    done = subprocess.run(["git", "show", f"HEAD:{path}"], cwd=ROOT, capture_output=True, text=True)
    return done.stdout if done.returncode == 0 else ""


def run(name, command, timings, **kwargs):
    start = time.monotonic()
    done = subprocess.run(command, cwd=ROOT, **kwargs)
    timings.append((name, time.monotonic() - start, done.returncode))
    return done.returncode


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--no-tests", action="store_true", help="skip the tool tests")
    parser.add_argument("--jobs", type=int, default=min(12, os.cpu_count() or 4), help="compiler jobs (default 12)")
    parser.add_argument("--no-checks", action="store_true",
                        help="build, identity and match only (scans and tests ran before with --checks-only)")
    parser.add_argument("--smoke", action="store_true",
                        help="also run the Debug title-screen smoke test (tools/smoke.py; SAGA_SMOKE=1 does the same)")
    parser.add_argument("--checks-only", action="store_true",
                        help="scans and tool tests only, without build or match (no lock on the shared base needed)")
    parser.add_argument("--allow-fragile", action="store_true",
                        help="accept lost functions listed in config/fragile-functions.txt")
    parser.add_argument("--allow-structure", action="store_true",
                        help="accept differing functions whose structural distance rose")
    args = parser.parse_args(argv)
    if args.checks_only:
        return checks_only(args)
    timings, failures, digests = [], [], {}
    total = time.monotonic()
    wait_for_memory()
    if run("build", ["make", f"-j{args.jobs}", "build"], timings, stdout=subprocess.DEVNULL):
        failures.append("build")
    if not failures:
        start = time.monotonic()
        digests = object_digests()
        state = proven_state()
        changed = sorted(k for k in set(digests) | set(state.get("objects", {}))
                         if digests.get(k) != state.get("objects", {}).get(k))
        # The skip is only sound when matching.json is the report this state proved: a matching.json
        # restored or edited since (a checkout, a rebase) must be recomputed, not refreshed.
        if not changed and state and state.get("matching") != matching_digest():
            changed = sorted(digests)
            print("identity: matching.json is not the proven report; matching again")
        timings.append(("identity", time.monotonic() - start, 0))
        print(f"identity: {len(changed)} of {len(digests)} objects changed code/data"
              + ("" if state else " (no proven state yet)"))
        for path in changed[:20]:
            print(f"  changed {path}")
        logs = ROOT / "build/proof"
        logs.mkdir(parents=True, exist_ok=True)
        env = dict(os.environ, PYTHONPATH=os.pathsep.join(filter(None, [str(ROOT / "tools/tests"), str(ROOT / "tools"), str(ROOT),
                                                                     os.environ.get("PYTHONPATH")])))
        # Three lanes beside the match, each running its commands one after another: the libclang scans
        # (each holds parses of the module headers, about 1 GB per worker), the other checks, and the tool tests. A lane
        # waits before each command while less than 6 GB of memory is available.
        lanes = [[c for c in CHECKS if c[0] in CLANG_SCANS], [c for c in CHECKS if c[0] not in CLANG_SCANS],
                 [] if args.no_tests else test_groups()]
        if args.no_checks:
            lanes = []
        results = []

        def lane(commands):
            for name, command in commands:
                wait_for_memory()
                python = os.environ.get("SAGA_CLANG_PYTHON", sys.executable) if name in CLANG_SCANS else sys.executable
                begin = time.monotonic()
                with open(logs / f"{name}.log", "w") as out, scan_lock(name):
                    code = subprocess.run([python, *command], cwd=ROOT, stdout=out, stderr=subprocess.STDOUT,
                                          env=env).returncode
                results.append((name, time.monotonic() - begin, code))

        watchers = [threading.Thread(target=lane, args=(commands,)) for commands in lanes]
        for watcher in watchers:
            watcher.start()
        wait_for_memory()
        if changed:
            if run("match", [sys.executable, "tools/match.py", "--update"], timings,
                   stdout=open(logs / "match.log", "w"), stderr=subprocess.STDOUT):
                failures.append("match")
        else:
            start = time.monotonic()
            if __package__:
                from .match import refresh
            else:
                from tools.match import refresh
            refresh()
            timings.append(("refresh", time.monotonic() - start, 0))
        if run("check", [sys.executable, "tools/check.py"], timings, stdout=open(logs / "check.log", "w"),
               stderr=subprocess.STDOUT):
            failures.append("check")
            print("check failed: see build/proof/check.log")
        # Runs with --no-checks too: the push gate proves with that flag, and an unaligned SSE global faults at run time.
        if run("sse_align", [sys.executable, "tools/sse_align.py"], timings, stdout=open(logs / "sse_align.log", "w"),
               stderr=subprocess.STDOUT):
            failures.append("sse_align")
            print("sse_align failed: see build/proof/sse_align.log")
        # Opt-in: it opens a game window and needs the retail data; it skips itself without them and under CI.
        if args.smoke or os.environ.get("SAGA_SMOKE") == "1":
            if run("smoke", [sys.executable, "tools/smoke.py"], timings, stdout=open(logs / "smoke.log", "w"),
                   stderr=subprocess.STDOUT):
                failures.append("smoke")
                print("smoke failed: see build/proof/smoke.log")
        for watcher in watchers:
            watcher.join()
        for name, seconds, code in results:
            timings.append((name, seconds, code))
            if code:
                failures.append(name)
                print(f"{name} failed: see build/proof/{name}.log")
    before = json.loads(subprocess.run(["git", "show", "HEAD:matching.json"], cwd=ROOT, capture_output=True,
                                       text=True, check=True).stdout)
    after = json.loads((ROOT / "matching.json").read_text())
    lost, fragile, summary = verdict(before, after)
    worse, structure = structure_verdict(before, after)
    open_after = parse_open((ROOT / OPEN).read_text()) if (ROOT / OPEN).is_file() else {}
    unrecorded, record = record_verdict(before, after, parse_open(committed_text(OPEN)), open_after)
    for name, seconds, code in timings:
        print(f"  {name:12} {seconds:7.1f} s{'  FAILED' if code else ''}")
    ok = (not failures and not lost and (not fragile or args.allow_fragile) and (not worse or args.allow_structure)
          and not unrecorded)
    if fragile:
        summary += (f"; {fragile} fragile lost, allowed (name them in the pull request)" if args.allow_fragile
                    else f"; {fragile} fragile lost (--allow-fragile, ALLOW_FRAGILE=1, accepts them)")
    summary += f"; {structure}" + (", allowed" if worse and args.allow_structure else
                                   " (--allow-structure, ALLOW_STRUCTURE=1, accepts them)" if worse else "")
    summary += f"; record {record}" + (f" (update {OPEN})" if unrecorded else "")
    if ok:
        record_state(digests)
    print(f"proof: {'PASS' if ok else 'FAIL'}; {summary}; {time.monotonic() - total:.0f} s"
          + (f"; failed: {', '.join(failures)}" if failures else ""))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
