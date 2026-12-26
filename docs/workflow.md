# Workflow

The rules for the source you write are in [source-rules.md](source-rules.md).

1. Map the function in [config/symbols.csv](../config/symbols.csv) (address,
   linker name, size, type; see [mapping/symbols.md](mapping/symbols.md)).
2. Implement it under `src/`, in the file of its retail compiland
   ([docs/codebase/units.md](codebase/units.md)). Types, prototypes and
   globals go in the module header that owns them; each unit includes the
   headers it uses, and every header compiles on its own. APIs missing from
   the bundled SDK go in `src/externals.h`.
3. Compare: `python3 tools/matching/fingerprint.py NuRand` (C name, linker
   name or address) prints the structural differences, the hints and the
   function's `tried` and `lead` from `config/functions-open.csv`;
   `python3 tools/decomp.py whyline NuRand` the source lines behind each
   difference; `make -j"$(nproc)" diff FUNC=NuRand` the objdiff view.
   `fingerprint.py --next` picks the next function. The loop and the order of
   fixes are in [the matching skill](../.claude/skills/saga-pc-decomp/SKILL.md); the technique is in
   [the compiler notes](https://github.com/opensagadev/decomp-tools/blob/main/notes/README.md) and
   [the idiom catalogue](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md).
4. Write what you tried and your lead into the function's row of
   `config/functions-open.csv`. Run `make proof` and commit `matching.json`,
   `config/functions-open.csv`, the README badges and `docs/badges/` with your
   change (`tools/check.py` fails when they disagree).
5. Open a pull request against `main`.

The PC executable decides identity, ABI, constants, layouts and control flow;
Android bodies are a starting point.

## Proving a change

`make proof` (`tools/proof.py`) builds, compares every object's code, data,
relocations and symbols with the last proven build (timestamps and debug
sections ignored, so comments do not count), runs `tools/match.py --update`
only when an object changed (it also rewrites `config/functions-open.csv`),
runs the scans, the tool tests
and `tools/sse_align.py`, and prints one verdict line. A sample (the counts are from an older tree):

```text
proof: PASS; functions 13513->13513 (+0 -0); data 15111->15111 (+0 -0); file data 972838->972838 bytes; bss ...; structure 2 closer, 0 worse; objdiff percent 1 up, 1 down; record 2 changed, 0 without record; 47 s
```

The counts compare the new `matching.json` with the committed one. Losses are
listed by address and fail; why an unrelated edit can lose a few functions is in
[symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md). A lost function of
`config/fragile-functions.txt` fails unless `make proof ALLOW_FRAGILE=1`.
Over the functions that differ before and after, the verdict counts those whose
structural distance fell and rose, and the objdiff percent changes as
information; a rise fails unless `make proof ALLOW_STRUCTURE=1`. A function that
still differs and whose structure changed, or whose percent moved by more than
half a point, needs new `tried` or `lead` text in `config/functions-open.csv`, also with the allow flags; when
more than 40 changed at once (a shared header or type change), the count is
printed and nothing is required per function.
Logs are in `build/proof/`. `--smoke` (or `SAGA_SMOKE=1`) also starts the Debug
build under Wine and checks that it reaches the title screen without a fault;
it skips without game data (`SAGA_GAME_DATA` or `res/`), a display or Wine.
`make -j"$(nproc)" match` alone refreshes `matching.json` without the rest.

## The matching report on pull requests

CI has no original executable, so it does not measure matching itself. You
commit the `matching.json` that `make match` or `make proof` wrote
(`tools/match.py --update`), and
[.github/workflows/matching-diff.yml](../.github/workflows/matching-diff.yml)
compares it with the `matching.json` at the pull request's merge base. It runs
`tools/decomp-tools/report/matching_diff.py` and posts the result as one comment on the pull
request, updated on every push: exact functions, exact and fuzzy match
percentages before and after, the counts of functions that became exact, lost
exact, improved or regressed, and a table of the changed functions by address
(grouped by unit when there are many). A pull request that does not commit an
updated `matching.json` shows no change. Run the same report locally with
`python3 tools/decomp-tools/report/matching_diff.py OLD.json NEW.json`.

## What the numbers measure

`matching.json` records, per function, exact equality and objdiff
similarity. The fuzzy badge is the objdiff-weighted coverage of the whole
original `.text` (unimplemented code counts as zero); the exact badge counts
the bytes of byte-identical functions plus the alignment padding that follows an
exact function, and the row under it counts game functions, once per address
([what each number counts](mapping/status.md#what-the-readme-numbers-measure)). Non-exact functions also get a `diff_class`, `diff_hunks` and
`idioms` ([docs/tools.md](tools.md) explains them). A data
row is only `exact` or `different`; `tools/datadiff.py` says why
([docs/codebase/data.md](codebase/data.md)). The mapping badges and every
byte they do not cover are explained in
[docs/mapping/status.md](mapping/status.md). None of these measure
playability.
