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
- `volatile` on other data only where evidence says the original had it: the reference builds keep the
  value in memory too, or no other source form explains the reloads. Name the evidence in the pull request.
  Never as a quick way to an exact function.
- A `NOLINT` on a line that is the original's form (the lint rules are general and have exceptions). Give the
  reason behind the mark.
- A declaration block `{ T local; ... }` only where the original's stack layout proves the scope: an
  address-taken local shares its slot with an earlier variable, no jump stands at the scope start, and no
  `if`, loop or inlined helper fits. Name the function in the pull request.
- `goto` for a shared cleanup or exit path.

## Banned, also when it would make a function exact

- A new `goto` that shapes control flow.
- `register`.
- Pragmas and per-function compiler flags.
- Branch hints.
- Doubled parentheses `((x))`.
- Extra blocks `{ }` that only steer the compiler, without the stack layout evidence named above.
- `volatile` on data that is not shared, without evidence that the original had it.
- Constant-first comparisons (`0 == x`).
- `__declspec(noinline)`, `__forceinline` and other marks that force an inlining decision. The original
  had none; the compiler decided per call site ([inlining.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/inlining.md)).
- A cast, declaration or reference whose only effect is to shift the unit's symbol numbers
  ([symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md)).

A function that matches only with one of these stays unmatched. A cast with no effect on the code is
removed, except an explicit narrowing cast on an assignment or argument (`u8 b = (u8)value;`), which is
ordinary source and may stay.

## What is already in the tree

- Existing `goto` statements stay until their function is reworked. Do not add new ones.
  `python3 tools/decomp.py oddscan --list --class goto` lists them.
- Existing inlining marks and symbol-number casts stay until their function or unit is reworked, like the
  `goto` statements. Do not add new ones.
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
  [calls-and-hooks.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/calls-and-hooks.md#the-empty-hooks).
- Values that the generated code shows were used at a point, by code that left nothing and that retail does
  not call, are named with `DECOMP_VALUES_USED(...)` from `src/decomp.h`, with no mark at the call. Never
  invent a print function or a format text for it.

## Process

- Never push to `main`. Land work through a pull request.
- Cap build parallelism: `make -j"$(nproc)"` or lower, never a bare `make -j`.
- No third-party precompiled files (toolchains, SDK libraries, game data) in the repository. Scripts
  fetch them from their original sources.

What CI enforces, and how, is in [ci-checks.md](ci-checks.md).
