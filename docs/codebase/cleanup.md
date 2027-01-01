# Cleanup: what a real codebase would not have

The goal is in [the source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md). This page covers the oddity scan, formatting,
what steers code generation, and lint.

`tools/decomp-tools/decomp.py oddscan` counts the oddities. It is a textual scan; heuristic classes such as `hex-name` and
the magic-number classes have some false positives. Vendored sources (`src/lib`) are counted apart.
Which classes CI fails on is in [CI checks](README.md#what-ci-checks).

```sh
tools/decomp-tools/decomp.py oddscan                          # table: count, files, top files per class
tools/decomp-tools/decomp.py oddscan --list --class noinline  # file:line list of one class
tools/decomp-tools/decomp.py oddscan --magic [--hints DIR]    # enum and flag candidates, ranked by use
```

The casts are counted by `tools/decomp-tools/decomp.py castscan` ([casts.md](casts.md)), unit declarations by
`tools/decomp-tools/decomp.py declscan` ([declarations.md](declarations.md)).

Kept on purpose: `(void)name;` reads of an `extern volatile` vblank counter; `*_VIEW` overlay types whose
size differs from the record; `noinline` marks, each naming the caller that would inline it.

## Formatting

`.clang-format` (LLVM base, indent 4, 140 columns) also sets `SeparateDefinitionBlocks: Always`,
`MaxEmptyLinesToKeep: 1`, `InsertBraces`, `RemoveSemicolon` and `InsertNewlineAtEOF`. `SortIncludes` stays
`Never` and `IncludeBlocks` `Preserve`: include order steers VC8 code generation (moving `<string.h>` and
`<stdio.h>` in game.cpp or `<new>` in nushadermanager.cpp changes code). The tree-wide reformat is listed in
`.git-blame-ignore-revs` (`git config blame.ignoreRevsFile .git-blame-ignore-revs`).

## What steers code generation

These look harmless and are not; prove every removal with `make proof`:

- Section pragmas and central data: gone. Every global lives in its owning unit
  ([data.md](data.md)).
- The number and kind of declarations a unit sees before a function ([Layout comments instead of STATIC_ASSERT](layout-comments.md#layout-comments-instead-of-static_assert)).
- Include order, `noinline` and `forceinline`, raw-offset casts and the remaining `*_VIEW` overlays.
- Which unit defines a function: VC8 inlines only within a unit ([units.md](units.md)).

## Lint

`make lint` runs clang-tidy with `.clang-tidy`, the rules of every game, on each unit. MSVC warnings are counted per code against `config/warning-budget.json`.
`readability-magic-numbers` and `readability-braces-around-statements` are not used: oddscan and
clang-format do those jobs.
