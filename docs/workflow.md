# Workflow

Never push to `main`. Work on a branch and land it through a pull request;
other people work on this repository too.

1. Map the function in [config/symbols.csv](../config/symbols.csv) (address,
   linker name, size, type; see [config/symbols.md](../config/symbols.md)).
   Unknown names are `fun_<8 hex digit VA>` and `dat_<address>`.
2. Implement it under `src/`, in the file of its retail compiland
   ([docs/codebase/units.md](codebase/units.md)). Types, prototypes and
   globals go in the module header that owns them; each unit includes the
   headers it uses, and every header compiles on its own. APIs missing from
   the bundled SDK go in `src/externals.h`.
3. Compare: `make -j"$(nproc)" diff FUNC=NuRand` (C name, linker name or
   address), and `python3 tools/matching/whyline.py NuRand` for the source
   lines behind each difference. The matching technique is in
   [docs/compiler/README.md](compiler/README.md) and
   [docs/compiler/idioms.md](compiler/idioms.md); read both before matching work.
4. Run `make proof` and commit `matching.json`, the README badges and
   `docs/badges/` with your change (`tools/check.py` fails when they disagree).
5. Open a pull request against `main`.

The PC executable decides identity, ABI, constants, layouts and control flow;
Android bodies are a starting point. Use named fields with stated offsets,
never byte-offset casts. Write globals and function statics that the original
zero-initialised with an explicit `= 0` or `= {0}`; never zero an automatic
local to hide an original uninitialised read.

## Proving a change

`make proof` (`tools/proof.py`) builds, compares every object's code, data,
relocations and symbols with the last proven build (timestamps and debug
sections ignored, so comments do not count), runs `tools/match.py --update`
only when an object changed, runs the budget guard, the scans, the tool tests
and `tools/sse_align.py`, and prints one line:

```text
proof: PASS; functions 13513->13513 (+0 -0); data 15111->15111 (+0 -0); file data 972838->972838 bytes; bss ...; 47 s
```

The counts compare the new `matching.json` with the committed one. Losses are
listed by address; a loss of a function listed in
[docs/compiler/fragile-flips.md](compiler/fragile-flips.md) is counted as a fragile flip.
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
`tools/matching_diff.py` and posts the result as one comment on the pull
request, updated on every push: exact functions, exact and fuzzy match
percentages before and after, the counts of functions that became exact, lost
exact, improved or regressed, and a table of the changed functions by address
(grouped by unit when there are many). A pull request that does not commit an
updated `matching.json` shows no change. Run the same report locally with
`python3 tools/matching_diff.py OLD.json NEW.json`.

## What the numbers measure

`matching.json` records, per function, exact equality and objdiff
similarity. The fuzzy badge is the objdiff-weighted coverage of the whole
original `.text` (unimplemented code counts as zero); the exact badge counts
byte-identical functions plus the alignment padding that follows an exact
function. Non-exact functions also get a `diff_class`, `diff_hunks` and
`idioms` (with capstone; [docs/tools.md](tools.md) explains them). A data
row is only `exact` or `different`; `tools/datadiff.py` says why
([docs/codebase/data.md](codebase/data.md)). The mapping badges and every
byte they do not cover are explained in
[docs/mapping/status.md](mapping/status.md). None of these measure
playability.
