# Cleanup: what a real codebase would not have

The goal and the allowed and banned forms are in [the source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md). This page covers
the oddity scan, formatting, what steers code generation, lint, and the house rules for enums, flags and
bitfields.

`tools/decomp.py oddscan` counts the oddities. It is a textual scan; heuristic classes such as `hex-name` and
the magic-number classes have some false positives. Vendored sources (`src/lib`) are counted apart.
Which classes CI fails on is in [CI checks](README.md#what-ci-checks).

```sh
python3 tools/decomp.py oddscan                          # table: count, files, top files per class
python3 tools/decomp.py oddscan --list --class noinline  # file:line list of one class
python3 tools/decomp.py oddscan --magic [--hints DIR]    # enum and flag candidates, ranked by use
```

The casts are counted by `tools/decomp.py castscan` ([casts.md](casts.md)), unit declarations by
`tools/decomp.py declscan` ([declarations.md](declarations.md)).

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

`make lint` runs clang-tidy with `.clang-tidy`, the rules of all our games, on each unit. MSVC warnings are counted per code against `config/warning-budget.json`.
`readability-magic-numbers` and `readability-braces-around-statements` are not used: oddscan and
clang-format do those jobs.

## House rules for enums, flags and bitfields

What VC8 does:

- A named constant (`#define` or enum member) instead of a literal is codegen-neutral. An enum constant
  has type `int`, so a mask `>= 0x80000000` becomes negative and can change unsigned comparisons, shifts and
  divisions; write such masks as `#define NAME 0x80000000u`.
- An enum type is `int`-sized and signed in C and in VC8 C++. Only `i32` fields, locals and parameters can
  become enum-typed without a codegen change; narrower fields keep their width
  (`u8 state; /* enum GAME_STATE */`), and a `u32` field turned into an enum changes unsigned comparisons.
- A bitfield is not codegen-neutral. VC8 narrows read-modify-writes to the byte that holds the bit, stores
  a multi-bit field with `xor r, [m]; and r, mask; xor [m], r` (I26 in [the idiom catalogue](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md)), and
  sign-extends a signed bitfield with `shl`/`sar`. These are the signatures of retail bitfields.

Rules:

1. Values of one field that name a state, mode, type or kind: an `enum` in the owning header, named
   `<OWNER>_<STATE>` after the Android decompilation where it has the enum. The field is typed as the enum
   only when it is `i32`; otherwise a comment names it.
2. Independent bits of one word: named masks next to the field, never numbers. Multi-bit masks get their
   own name (`..._MASK`).
3. A bitfield only where retail shows a bitfield signature or the field already is one; never as a
   matching guess.
4. No enum member is named after its value (`FOO_0x10`, `STATE_3`).
5. Use the names that exist: our tree, the Android decompilation (`oddscan.py --magic --hints DIR`), string
   tables in the executable (config keywords, AI action and condition names) and sibling-build symbols as
   hints. A name without evidence is descriptive, never invented to look original. How values get names
   is in [magic-values.md](magic-values.md).
