# AGENTS.md

## Goal

Write source that plausibly is the original and compiles to identical code with VC8.
No hacks: a function that matches only with a banned form stays unmatched.

## Before you start

- Merge the current `main` into your branch.
- Read [docs/source-rules.md](docs/source-rules.md). It owns the source-form rules; follow it exactly.
- Work on a branch. Never push to `main`. Keep one pull request per task and let it grow; keep it a
  draft until it holds a substantial batch.

## The matching loop, for one function

1. Take the function you were given, or the next one from `python3 tools/matching/fingerprint.py --next`
   (`--group A`, `--min-size N`, `-n COUNT`).
2. Run `python3 tools/matching/fingerprint.py NAME` for its state, its hints and what was tried, and
   `python3 tools/matching/whyline.py NAME` for the source lines behind each difference.
3. Fix in this order: calls; branches and returns; field and global access counts; frame and saved
   registers; only then registers and instruction order ([compiler notes](docs/compiler/README.md),
   [idioms](docs/compiler/idioms.md)).
4. Keep a change when the structural distance falls and no exact function is lost, even when the objdiff
   percent falls.
   Once the distance is 0, do not guess registers: write down per variable which register or stack slot
   retail and ours use, find the first place where they part, and apply the counting rules of
   [registers.md](docs/compiler/registers.md), [stack-frames.md](docs/compiler/stack-frames.md) and
   [x87.md](docs/compiler/x87.md) to what the compiler decided in our build:
   `python3 tools/matching/c2trace.py registers UNIT NAME` (`--compare A B` for two variables),
   `c2trace.py slots UNIT NAME` and `c2trace.py operands UNIT NAME`. `whyline.py` does not show a difference that is only a
   jump target; compare the bytes when it lists nothing.
5. Do not repeat what `tried` lists unless you have a new reason, and write that reason down.
6. When you stop, write what you tried (the change and its result as distance or percent) and your lead
   into the function's row of [config/functions-open.csv](config/functions-open.csv), also when nothing
   helped. A `lead` starting with `parked:` takes the function out of the queue; give the reason after it.

## Where the work pays

- Shape first, registers second: one worker does both passes on a function before moving on.
- Prefer functions of 0.5 to 2 KB with a low distance. Functions over 2 KB have several defects each and
  cost many times more per closed function; take one only with a concrete lead in its row.
- A row whose `lead` names one compiler decision with no natural source form is finished. Park it; do not
  run it again.
- Never run a permuter or any other search over source variants. Find the cause with `fingerprint.py`,
  `whyline.py` and `c2trace.py`, then write the form a programmer would have written.
- A rule that will help on other functions goes into [idioms](docs/compiler/idioms.md) in the same commit.

## Stop rules

- Use the token or time budget per function that your task gives. Without one, stop a function after
  about ten compiles without a lower distance.
- Stop a batch when the last twenty functions closed fewer than three, and report that instead of going on.

## Shared headers and types

- A correct type or declaration wins over the fragile functions
  ([symbol-ids.md](docs/compiler/symbol-ids.md#the-fragile-list)). Prove it with
  `make proof ALLOW_FRAGILE=1` and name the lost functions in the pull request.
- Never drop a correct type change to keep fragile functions exact.
- Before you guess a type, check the [Android decompilation](https://github.com/opensagadev/saga) and the
  sibling functions in the same unit.

## Before every commit

- `make proof` must pass. A structural distance that rose for a good reason is accepted with
  `make proof ALLOW_STRUCTURE=1`; say why in the pull request. A function that still differs and whose
  structure changed, or whose percent moved by more than half a point, needs new text in its row of
  `config/functions-open.csv`, also with the allow flags. The proof compares with the last commit, so run
  it before you commit your change, not after.
- Commit the files it rewrites with your change: `matching.json`, `config/functions-open.csv`, the README
  badges and `docs/badges/`. Never edit them by hand, except the `tried` and `lead` cells.
- Never lose an exact function silently.

## Do not clutter the repository

- No new tool or script for a one-off job, since nobody maintains it: keep scratch scripts outside the
  repository. A reusable check goes into an existing tool, with a test.
- No new documentation page. No session log, round number, date, thread name, container path, or count a
  command can print, in any document: they go stale at once. A new compiler finding goes into the existing
  page, under the symptom it explains, with the function it was measured on.
- Never raise a ceiling in `config/*-budget.json`, edit or skip a test, or add `NOLINT` to get green: fix
  the cause, or stop and report: a green run that hides a problem misleads everyone after you.
- Nothing under `build/`, `res/`, and no third-party binaries in a commit: they are generated or not ours.
- Do not reformat or rename outside your task: it buries the change in review.
- Delete what your change makes dead: dead code misleads the next agent.

## Commits

Add yourself as co-author with one trailer at the end of every commit message, naming the model that did
the work, as the existing history does: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
Keep the human author as the commit author and any other co-author trailers.
