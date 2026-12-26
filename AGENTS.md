# AGENTS.md

Source that plausibly is the original and compiles to identical code with VC8. Every function is exact today;
keep it that way, without hacks.

## Before you start

- Read [docs/source-rules.md](docs/source-rules.md) before you edit `src/`. It owns the source-form rules.
  [docs/README.md](docs/README.md) lists the other pages: open the one your task needs.
- To make a function match again, use the `saga-pc-decomp` skill
  ([SKILL.md](.claude/skills/saga-pc-decomp/SKILL.md) if your tool does not list it).
- Merge the current `main` into your branch and look at the open pull requests, so you do not redo work.
- Work on a branch, never push to `main`. One pull request per task, a draft until it holds a substantial
  batch. Merge only when the owner asked for it.

## Decide or ask

- Decide matching questions yourself by the goal above, and say in the pull request what you chose.
- Before you guess a type, check the [Android decompilation](https://github.com/opensagadev/saga) and the
  sibling functions in the same unit.
- Ask the owner first for: a new `// MATCH-EXCEPTION:`, a raised ceiling in `config/*-budget.json`, a rewrite
  of someone else's branch, or deleting files that you did not create. Go on with other work while you wait.
- Never lose an exact function silently. A correct type or declaration wins over a fragile function
  ([symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md#the-fragile-list)):
  prove it with `make proof ALLOW_FRAGILE=1` and name the lost functions in the pull request. Any other loss is
  acceptable only when the new source is clearly closer to the original; name the function and the reason there.

## Before every commit

- For a change to source, the symbol map or the tools, `make proof` must pass, except for a loss named as above. It
  compares with the last commit, so run it before you commit. For documents only, `python3 tools/check.py` is enough.
- After a change to `config/symbols.csv`, `config/units.csv` or a unit's globals, also run
  `make check-objects`: CI runs it and `make proof` does not.
- Commit what the proof rewrites: `matching.json`, the README badges and `docs/badges/`. Never edit them by hand;
  after a merge conflict in them, run the proof again.
- Never report a check as passed that you did not run. Report a test that also fails without your change as
  such; do not skip it.

## Keep the repository small

- No tool or script for a one-off job: keep those outside the repository. A reusable check goes into an
  existing tool, with a test.
- No new documentation page. No session log, date, thread name, container path, or count a command can print,
  in any document: they go stale at once.
- Do not edit or skip a test or add `NOLINT` to get green: fix the cause.
  [docs/source-rules.md](docs/source-rules.md) says when `NOLINT` and `volatile` are fine.
- Nothing under `build/`, `lib/` or `res/`, and no third-party binaries in a commit.
- Do not reformat or rename outside your task, and delete what your change makes dead.
- Remove the worktrees and scratch directories you created when their work is pushed.

## Commits

End every commit message with one co-author trailer that names the model that did the work, for example
`Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>`. Use your own model name. Keep the human author as the
commit author and any other co-author trailers.
