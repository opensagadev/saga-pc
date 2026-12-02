# AGENTS.md

Notes for AI agents contributing to saga-pc. Read [CONTRIBUTING.md](CONTRIBUTING.md)
first for setup, the workflow and the rules CI enforces; [docs/README.md](docs/README.md)
lists the other documents and [docs/tools.md](docs/tools.md) the tools.

## Goal

A codebase that resembles the original source and compiles to identical code.
Find out why a function does not match and what the original most likely
looked like; do not game the compiler or the metrics.

## Rules

- Never push to `main`. Work on a branch and land it through a pull request,
  with the `matching.json` that `make proof` or `make match` wrote; other
  people work on this repository too. Do not rewrite others' history.
- Before matching work, read [the compiler notes](docs/compiler/README.md) and
  [the idiom catalogue](docs/compiler/idioms.md). Empty debug hooks are written in
  the form of [calls-and-hooks.md](docs/compiler/calls-and-hooks.md#the-empty-hooks).
- Write natural source. No `goto`, branch hints or other constructs the
  original plausibly did not have, just to coax a match. Extra locals
  (parameter copies, values read into a local first) are ordinary source.
  Unavoidable unnatural source is marked with a `// MATCH-EXCEPTION:` comment
  that says why.
- Unknown names are `fun_<8 hex digit retail VA>` and `dat_<address>`. An
  invented descriptive name may carry a `Pc` suffix.
- Write sizes and counts as `sizeof(x)` or `sizeof(a) / sizeof(a[0])`; there is
  no `ARRAY_COUNT` macro.
- Never write `// clang-format off`. Leave a line over the column limit as it
  is.
- Always cap build parallelism (`make -j"$(nproc)"` or lower); never a bare
  `make -j`.
- No third-party precompiled files (toolchains, SDK libraries, game data) in
  the repository; scripts fetch them from their original sources.

## Commits

Add yourself as co-author with one trailer at the end of every commit message,
naming the model that did the work, as the existing history does:

```
Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
```

Keep the human author as the commit author and any other co-author trailers.
