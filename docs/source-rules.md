# Source rules

This page owns the rules for how source is written. Other documents link here and do not restate them.
Where another document disagrees, this page is right.

## Goal

Source that plausibly is the original and compiles to identical code. When a function differs, find out
why and what the original most likely looked like. Do not coax the compiler.

## Allowed, with no marker

- Local declarations in any order.
- Extra locals: a parameter copied into a local, a value read into a local before its use, a second
  pointer to a global.
- Unused locals and dead initialisers (`f32 distance = 0.0f;`).
- A cast that changes the generated code.
- Flipped comparisons, another statement order, any ordinary loop form, a helper call instead of open
  code.
- `volatile` on data that really is shared between threads.
- `goto` for a shared cleanup or exit path.

## Banned, also when it would make a function exact

- A new `goto` that shapes control flow.
- `register`.
- Pragmas and per-function compiler flags.
- Branch hints.
- Doubled parentheses `((x))`.
- Extra blocks `{ }` that only steer the compiler.
- `volatile` on data that is not shared.
- Constant-first comparisons (`0 == x`).

A function that matches only with one of these stays unmatched. Casts that have no effect on the code are
removed.

## What is already in the tree

- Existing `goto` statements stay until their function is reworked. Do not add new ones.
  `python3 tools/scan/oddscan.py --list --class goto` lists them.
- Unavoidable unnatural source that is already in the tree carries `// MATCH-EXCEPTION:` with the reason.
  Do not add a new exception without the project owner's agreement.

## Spelling

- Never write `// clang-format off`. Leave an over-long line as it is.
- Write sizes and counts as `sizeof(x)` or `sizeof(a) / sizeof(a[0])`. There is no `ARRAY_COUNT` macro.
- Unknown names are `fun_<8 hex digit retail VA>` for functions and `dat_<address>` for data. An invented
  descriptive name may carry a `Pc` suffix ([names.md](codebase/names.md)).
- Access fields by name, with their offsets stated in [layout comments](codebase/layout-comments.md).
  Never use byte-offset casts.
- Write globals and function statics that the original zero-initialised with an explicit `= 0` or `= {0}`.
  Never zero an automatic local to hide an uninitialised read the original had.
- Empty debug hooks are written in the form of
  [calls-and-hooks.md](compiler/calls-and-hooks.md#the-empty-hooks).

## Process

- Never push to `main`. Land work through a pull request.
- Cap build parallelism: `make -j"$(nproc)"` or lower, never a bare `make -j`.
- No third-party precompiled files (toolchains, SDK libraries, game data) in the repository. Scripts
  fetch them from their original sources.

What CI enforces, and how, is in [ci-checks.md](ci-checks.md).
