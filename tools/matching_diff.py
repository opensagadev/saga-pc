#!/usr/bin/env python3
"""Markdown report of the matching changes between two matching.json files (base and pull request).

The pull request workflow (.github/workflows/matching-diff.yml) posts it as a comment. Functions are
compared by original address; aliases at one address (COMDAT-folded or scalar/vector deleting
destructors) count once, with the best score among them.
"""
from __future__ import annotations

import argparse
from collections import defaultdict
from dataclasses import dataclass
import html
import json
from pathlib import Path
import sys

REPORT_MARKER = "<!-- saga-pc-matching-report -->"
EPSILON = 0.000001


@dataclass(frozen=True)
class Function:
    address: int
    label: str
    unit: str | None
    status: str
    exact: bool
    score: float | None  # objdiff percent; None when nothing was compared
    distance: int | None = None  # structural distance (tools/matching/fingerprint.py); None when not recorded


@dataclass(frozen=True)
class Report:
    exact_percent: float
    fuzzy_percent: float
    exact_functions: int
    mapped_functions: int
    functions: dict[int, Function]


@dataclass(frozen=True)
class Change:
    old: Function | None
    new: Function | None

    @property
    def current(self):
        return self.new or self.old

    @property
    def old_score(self):
        return 100.0 if self.old and self.old.exact else (self.old.score or 0.0) if self.old else 0.0

    @property
    def new_score(self):
        return 100.0 if self.new and self.new.exact else (self.new.score or 0.0) if self.new else 0.0

    @property
    def delta(self):
        return self.new_score - self.old_score

    @property
    def gained(self):
        return bool(self.new and self.new.exact) and not (self.old and self.old.exact)

    @property
    def lost(self):
        return bool(self.old and self.old.exact) and not (self.new and self.new.exact)

    @property
    def improved(self):
        return self.gained or (not self.lost and self.delta > EPSILON)

    @property
    def regressed(self):
        return self.lost or (not self.gained and self.delta < -EPSILON)

    @property
    def unit(self):
        return (self.new and self.new.unit) or (self.old and self.old.unit) or "(no unit)"


def _entry(record):
    exact = bool(record.get("exact_match"))
    score = record.get("objdiff_percent")
    if score is not None:
        score = float(score)
        if not 0.0 <= score <= 100.0:
            raise ValueError(f"{record.get('name')}: objdiff percent outside 0..100: {score}")
    units = record.get("units") or []
    distance = (record.get("structure") or {}).get("distance")
    return exact, score, str(record.get("name") or record.get("symbol")), units[0] if units else None, \
        str(record.get("status") or ""), distance


def _rank(entry):
    exact, score, _, unit, status, _ = entry
    return (exact, score is not None, score or 0.0, unit is not None, status != "unknown size")


def load_report(path: Path) -> Report:
    """Headline measures and functions by address from a matching.json (format 2, or 3 without per-copy
    "objects" and hashes)."""
    with path.open(encoding="utf-8") as file:
        report = json.load(file)
    if not isinstance(report, dict) or not isinstance(report.get("functions"), list):
        raise ValueError(f"{path}: not a matching.json report")
    try:
        progress = report["progress"]
        # exact_match_percent is the README's number; a report from before it has the older measure.
        exact_percent = float(progress.get("exact_match_percent", progress["matching_with_padding_percent"]))
        fuzzy_percent = float(progress["fuzzy_coverage_percent"])
    except (KeyError, TypeError, ValueError) as error:
        raise ValueError(f"{path}: report has no valid progress measures ({error})") from error

    grouped = defaultdict(list)
    for record in report["functions"]:
        try:
            address = int(str(record["address"]), 0)
        except (KeyError, TypeError, ValueError) as error:
            raise ValueError(f"{path}: function record without a valid address: {record!r:.200}") from error
        grouped[address].append(_entry(record))

    # Functions are counted once per address, from the records, so that two reports compare the same way
    # whatever counts their progress block carries. An address without a sized row is an alias or a label.
    sized = {int(str(record["address"]), 0) for record in report["functions"] if record.get("target_size")}
    functions = {}
    for address, entries in grouped.items():
        entries.sort(key=_rank, reverse=True)
        exact, score, name, unit, status, distance = entries[0]
        names = list(dict.fromkeys(entry[2] for entry in entries))
        label = " / ".join(names[:2]) + (f" / +{len(names) - 2} aliases" if len(names) > 2 else "")
        functions[address] = Function(address, label, unit, status, exact, score, distance)
    exact_functions = sum(functions[address].exact for address in sized)
    return Report(exact_percent, fuzzy_percent, exact_functions, len(sized), functions)


def compare(old: dict[int, Function], new: dict[int, Function]) -> list[Change]:
    """Functions whose exact state, objdiff score or presence changed, most important first."""
    changes = []
    for address in old.keys() | new.keys():
        change = Change(old.get(address), new.get(address))
        appeared = change.old is None or change.new is None
        if appeared or change.gained or change.lost or abs(change.delta) > EPSILON \
                or change.old.status != change.new.status:
            changes.append(change)
    return sorted(changes, key=_sort_key)


def _sort_key(change):
    priority = 0 if change.lost else 1 if change.regressed else 2 if change.gained else 3 if change.improved else 4
    return priority, -abs(change.delta), change.unit, change.current.address


def _state(function):
    if function is None:
        return "absent"
    if function.exact:
        return "exact"
    if function.score is None:
        return function.status or "unmatched"
    precision = 4 if 0 < function.score < 0.01 else 2
    return f"{function.score:.{precision}f}%"


def _points(delta):
    precision = 4 if abs(delta) < 0.01 else 2
    return f"{delta:+.{precision}f} pp"


def _headline(old, new, unit="%", digits=3):
    delta = new - old
    arrow = "▲" if delta > EPSILON else "▼" if delta < -EPSILON else "—"
    if unit == "%":
        text = "no change" if arrow == "—" else f"{delta:+.{digits}f} pp"
        return f"{old:.{digits}f}% → **{new:.{digits}f}%** ({arrow} {text})"
    text = "no change" if arrow == "—" else f"{delta:+,}"
    return f"{old:,} → **{new:,}** ({arrow} {text})"


def _cell(value):
    return html.escape(value, quote=False).replace("|", "&#124;")


def _change_table(changes):
    lines = ["| Function | Unit | Change |", "|---|---|---:|"]
    for change in changes:
        current = change.current
        lines.append(f"| <code>{_cell(current.label)}</code><br><sub>{current.address:#010x}</sub> | "
                     f"<code>{_cell(change.unit)}</code> | {_state(change.old)} → {_state(change.new)}"
                     f"<br><sub>{_points(change.delta)}</sub> |")
    return lines


def _unit_table(changes, limit):
    groups = defaultdict(list)
    for change in changes:
        groups[change.unit].append(change)
    ranked = sorted(groups.items(), key=lambda item: (-len(item[1]), item[0]))
    lines = ["### Changes by unit", "", "| Unit | Improved | Regressed | Exact + | Exact − |",
             "|---|---:|---:|---:|---:|"]

    def row(name, grouped):
        lines.append(f"| <code>{_cell(name)}</code> | {sum(c.improved for c in grouped)} | "
                     f"{sum(c.regressed for c in grouped)} | {sum(c.gained for c in grouped)} | "
                     f"{sum(c.lost for c in grouped)} |")

    for name, grouped in ranked[:limit]:
        row(name, grouped)
    if len(ranked) > limit:
        row(f"Other {len(ranked) - limit} units", [c for _, grouped in ranked[limit:] for c in grouped])
    return lines


def _structure(old, new, limit=30):
    """Lines of the "Structure" section: functions that differ on both sides whose distance fell or rose."""
    moved = []
    for address in old.functions.keys() & new.functions.keys():
        before, after = old.functions[address], new.functions[address]
        if before.distance is not None and after.distance is not None and before.distance != after.distance:
            moved.append((after.distance - before.distance, address, before, after))
    if not moved:
        return []
    lines = ["", "### Structure", "",
             "Structural distance (tools/matching/fingerprint.py) of functions that differ before and after."]
    for title, rows in (("Fell", sorted(m for m in moved if m[0] < 0)),
                        ("Rose", sorted((m for m in moved if m[0] > 0), key=lambda m: (-m[0], m[1])))):
        if not rows:
            continue
        lines += ["", f"{title} ({len(rows)}):", "", "| Function | Unit | Distance |", "|---|---|---:|"]
        for _, address, before, after in rows[:limit]:
            lines.append(f"| <code>{_cell(after.label)}</code><br><sub>{address:#010x}</sub> | "
                         f"<code>{_cell(after.unit or '(no unit)')}</code> | {before.distance} → {after.distance} |")
        if len(rows) > limit:
            lines.append(f"| {len(rows) - limit} more | | |")
    return lines


def render(old: Report, new: Report, changes: list[Change], old_label: str, new_label: str,
           detail_limit: int = 50, unit_limit: int = 25) -> str:
    gained = sum(change.gained for change in changes)
    lost = sum(change.lost for change in changes)
    improved = sum(change.improved for change in changes)
    regressed = sum(change.regressed for change in changes)
    lines = [
        REPORT_MARKER,
        "## Matching report",
        "",
        f"Comparing `{_cell(old_label)}` (merge base) → `{_cell(new_label)}` (this pull request), from the committed "
        "`matching.json`.",
        "",
        "| Measure | Change |",
        "|---|---|",
        f"| Exact functions | {_headline(old.exact_functions, new.exact_functions, unit='')} "
        f"of {new.mapped_functions:,} |",
        f"| Exact match (code by size, with padding) | {_headline(old.exact_percent, new.exact_percent)} |",
        f"| Fuzzy match | {_headline(old.fuzzy_percent, new.fuzzy_percent)} |",
        "",
    ]
    if not changes:
        lines.append("✅ **No function changed.**")
        return "\n".join(lines + _structure(old, new)) + "\n"

    verdict = "⚠️" if lost else "🟡" if regressed else "✅"
    lines += [f"{verdict} **+{gained:,} exact** · **−{lost:,} exact lost** · **{improved:,} improved** · "
              f"**{regressed:,} regressed** · {len(changes):,} changed", ""]
    if detail_limit == 0 or len(changes) <= detail_limit:
        lines += ["### Function changes", "", *_change_table(changes)]
    else:
        lines += _unit_table(changes, unit_limit)
        lines += ["", f"<details><summary>Lost exact, regressions, gained exact and largest improvements "
                      f"({detail_limit} of {len(changes)})</summary>", "",
                  *_change_table(changes[:detail_limit]), "", "</details>"]
    lines += _structure(old, new)
    lines += ["", "<sub>Scores are objdiff's per-function match; exact means byte-identical. Functions are "
                  "compared by original address, aliases at one address count once.</sub>"]
    return "\n".join(lines) + "\n"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("old", type=Path, help="base matching.json")
    parser.add_argument("new", type=Path, help="pull request matching.json")
    parser.add_argument("--old-label")
    parser.add_argument("--new-label")
    parser.add_argument("--detail-limit", type=int, default=50, help="rows before grouping by unit (0: all)")
    parser.add_argument("--unit-limit", type=int, default=25, help="unit rows in a grouped report")
    args = parser.parse_args(argv)
    try:
        old, new = load_report(args.old), load_report(args.new)
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f"matching_diff.py: {error}", file=sys.stderr)
        return 2
    sys.stdout.write(render(old, new, compare(old.functions, new.functions), args.old_label or str(args.old),
                            args.new_label or str(args.new), max(args.detail_limit, 0), max(args.unit_limit, 1)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
