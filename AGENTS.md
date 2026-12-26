# AGENTS.md

## Goal

Write source that plausibly is the original and compiles to identical code with VC8.
No hacks: a function that matches only with a banned form stays unmatched.

## Before you start

- For matching work, use the `saga-pc-decomp` skill. If your tool does not list it, read
  [.claude/skills/saga-pc-decomp/SKILL.md](.claude/skills/saga-pc-decomp/SKILL.md); it owns the matching loop.
- Read [docs/source-rules.md](docs/source-rules.md) before you edit `src/`. It owns the source-form rules;
  follow it exactly. [docs/README.md](docs/README.md) lists the other pages: open the one your task needs.
- Merge the current `main` into your branch, and look at the open pull requests, so you do not redo work.
- Work on a branch. Never push to `main`. Keep one pull request per task and let it grow; keep it a
  draft until it holds a substantial batch. Merge only when the owner asked for it.

## Decide or ask

- Decide matching questions yourself by the goal above, and say in the pull request what you chose. That
  includes a more faithful source that loses an exact function: keep it and name the loss.
- Ask the owner first for: a new `// MATCH-EXCEPTION:`, a raised ceiling, a rewrite of someone else's branch,
  or deleting files that you did not create. Go on with other work while you wait.

## Shared headers and types

- A correct type or declaration wins over the fragile functions
  ([symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md#the-fragile-list)). Prove it with
  `make proof ALLOW_FRAGILE=1` and name the lost functions in the pull request.
- Never drop a correct type change to keep fragile functions exact.
- Before you guess a type, check the [Android decompilation](https://github.com/opensagadev/saga) and the
  sibling functions in the same unit.

## Before every commit

- `make proof` must pass (one exception below) for a change to source, the symbol map or the tools. It compares with the last
  commit, so run it before you commit, not after. A change to documents only needs `python3 tools/check.py`.
- A structural distance that rose for a good reason is accepted with `make proof ALLOW_STRUCTURE=1`; say why
  in the pull request. A function that still differs and whose structure changed, or whose percent moved by
  more than half a point, needs new text in its row of `config/functions-open.csv`, also with the allow flags.
- After a change to `config/symbols.csv`, `config/units.csv` or a unit's globals, also run
  `make check-objects`: CI runs it and `make proof` does not.
- Commit the files the proof rewrites with your change: `matching.json`, `config/functions-open.csv`, the
  README badges and `docs/badges/`. Never edit them by hand, except the `tried` and `lead` cells. After a
  merge conflict in them, run the proof again instead of merging the text.
- The exception: the proof always fails on a lost exact function that is not on the fragile list. You may commit over that one
  failure only when the new source is clearly closer to the original; name the function and the reason in the
  pull request.
- Never lose an exact function silently, and never report a check as passed that you did not run. A test that
  also fails without your change is reported as such, not fixed by skipping it.

## Do not clutter the repository

- No new tool or script for a one-off job, since nobody maintains it: keep scratch scripts outside the
  repository. A reusable check goes into an existing tool, with a test.
- No new documentation page. No session log, round number, date, thread name, container path, or count a
  command can print, in any document: they go stale at once. A new compiler finding goes into the existing
  page, under the symptom it explains, with the function it was measured on.
- Never raise a ceiling in `config/*-budget.json` on your own, edit or skip a test, or add `NOLINT` to get
  green: fix the cause, or stop and report. A green run that hides a problem misleads everyone after you.
  The owner allows a `NOLINT`, and `volatile`, on a line that is the original's form, with the count that
  goes with it: [docs/source-rules.md](docs/source-rules.md) says when.
- Nothing under `build/`, `res/`, and no third-party binaries in a commit: they are generated or not ours.
- Do not reformat or rename outside your task: it buries the change in review.
- Delete what your change makes dead: dead code misleads the next agent.
- Remove the worktrees and scratch directories you created when their work is pushed.

## Commits

Add yourself as co-author with one trailer at the end of every commit message, naming the model that did
the work, for example `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`. Use your own model name, not
the one in the example or in older commits.
Keep the human author as the commit author and any other co-author trailers.
