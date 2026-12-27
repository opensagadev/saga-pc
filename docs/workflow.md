# Workflow

The rules for the source you write are in [source-rules.md](source-rules.md).

1. Map the function in [config/symbols.csv](../config/symbols.csv) (address,
   linker name, size, type; see [mapping/symbols.md](mapping/symbols.md)).
2. Implement it under `src/`, in the file of its retail compiland
   ([docs/codebase/units.md](codebase/units.md)). Types, prototypes and
   globals go in the module header that owns them; each unit includes the
   headers it uses, and every header compiles on its own. APIs missing from
   the bundled SDK go in `src/externals.h`.
3. Compare: `python3 tools/decomp.py fingerprint NuRand` (C name, linker
   name or address) prints the structural differences and the hints;
   `python3 tools/decomp.py whyline NuRand` the source lines behind each
   difference; `make -j"$(nproc)" diff FUNC=NuRand` the objdiff view.
   The loop and the order of
   fixes are in [compiler/README.md](compiler/README.md); the technique is in
   [the compiler notes](https://github.com/opensagadev/decomp-tools/blob/main/notes/README.md) and
   [the idiom catalogue](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md).
4. Run `make proof` and commit `matching.json`, the README badges and
   `docs/badges/` with your change (`tools/check.py` fails when they disagree).
5. Open a pull request against `main`.

The PC executable decides identity, ABI, constants, layouts and control flow;
Android bodies are a starting point.

## Proving a change

`make proof` (`tools/proof.py`) builds, compares every object's code, data,
relocations and symbols with the last proven build (timestamps and debug
sections ignored, so comments do not count), runs `tools/match.py --update`
only when an object changed, runs the scans, the tool tests
and `tools/sse_align.py`, and prints one verdict line. A sample (the counts are from an older tree):

```text
proof: PASS; functions 13513->13513 (+0 -0); data 15111->15111 (+0 -0); file data 972838->972838 bytes; bss ...; structure 2 closer, 0 worse; objdiff percent 1 up, 1 down; 47 s
```

The counts compare the new `matching.json` with the committed one. Losses are
listed by address and fail; why an unrelated edit can lose a few functions is in
[symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md). A lost function of
`config/fragile-functions.txt` fails unless `make proof ALLOW_FRAGILE=1`.
Over the functions that differ before and after, the verdict counts those whose
structural distance fell and rose, and the objdiff percent changes as
information; a rise fails unless `make proof ALLOW_STRUCTURE=1`.
Logs are in `build/proof/`. `--smoke` (or `SAGA_SMOKE=1`) also starts the Debug
build under Wine and checks that it reaches the title screen without a fault;
it skips without game data (`SAGA_GAME_DATA` or `res/`), a display or Wine.
`make -j"$(nproc)" match` alone refreshes `matching.json` without the rest.

## The matching report on pull requests

CI has no original executable. It can still tell which functions and data are exact: `make check-matches`
([tools/matchcheck.py](../tools/matchcheck.py)) compares its own build with the hashes of the original's bytes in
[config/retail-hashes.csv](../config/retail-hashes.csv), and the Build job fails when `matching.json` says something
else. `make match` writes the hashes. The original never changes, so a pull request that alters a hash fails too; it
may add hashes for symbols it maps anew, which only someone with the original can confirm (`make proof`).

CI does not measure percentages or the whole exe match. You
commit the `matching.json` that `make match` or `make proof` wrote
(`tools/match.py --update`), and
[.github/workflows/matching-report.yml](../.github/workflows/matching-report.yml)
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

## Rules for a contribution

Write source that plausibly is the original and compiles to identical code with VC8. Every function is exact
today; keep it that way, without hacks.

### Before you start

- Read [source-rules.md](source-rules.md) before you edit `src/`. It owns the source-form rules.
  [README.md](README.md) lists the other pages: open the one your task needs.
- To make a function match again, follow the working method in
  [compiler/README.md](compiler/README.md#working-method-additions).
- Merge the current `main` into your branch and look at the open pull requests, so you do not redo work.
- Work on a branch, never push to `main`. One pull request per task, a draft until it holds a substantial
  batch. Merge only when the owner asked for it.

### Decide or ask

- Decide matching questions yourself by the goal above, and say in the pull request what you chose.
- Before you guess a type, check the [Android decompilation](https://github.com/opensagadev/saga) and the
  sibling functions in the same unit.
- Ask the owner first for: a new `// MATCH-EXCEPTION:`, a raised ceiling in `config/*-budget.json`, a rewrite
  of someone else's branch, or deleting files that you did not create. Go on with other work while you wait.
- Never lose an exact function silently. A correct type or declaration wins over a fragile function
  ([symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md#the-fragile-list)):
  prove it with `make proof ALLOW_FRAGILE=1` and name the lost functions in the pull request. Any other loss is
  acceptable only when the new source is clearly closer to the original; name the function and the reason there.

### Before every commit

- For a change to source, the symbol map or the tools, `make proof` must pass, except for a loss named as above. It
  compares with the last commit, so run it before you commit. For documents only, `python3 tools/check.py` is enough.
- After a change to `config/symbols.csv`, `config/units.csv` or a unit's globals, also run
  `make check-objects`: CI runs it and `make proof` does not.
- Commit what the proof rewrites: `matching.json`, the README badges and `docs/badges/`. Never edit them by hand;
  after a merge conflict in them, run the proof again.
- Never report a check as passed that you did not run. Report a test that also fails without your change as
  such; do not skip it.

### Keep the repository small

- No tool or script for a one-off job: keep those outside the repository. A reusable check goes into an
  existing tool, with a test.
- No new documentation page. No session log, date, thread name, container path, or count a command can print,
  in any document: they go stale at once.
- Do not edit or skip a test or add `NOLINT` to get green: fix the cause.
  [source-rules.md](source-rules.md) says when `NOLINT` and `volatile` are fine.
- Nothing under `build/` or `lib/`, no game files, and no third-party binaries in a commit.
- Do not reformat or rename outside your task, and delete what your change makes dead.
- Remove the worktrees and scratch directories you created when their work is pushed.

### Commits

An AI agent ends every commit message with one co-author trailer that names its model, for example
`Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`. The human stays the
commit author and other co-author trailers stay.
