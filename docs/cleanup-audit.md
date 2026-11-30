# Cleanup audit: what a real codebase would not have

The goal is source that looks like the original and compiles to identical code. This page lists what
does not look like that yet, which parts are kept on purpose, and the rules that keep it from coming
back. The readability cleanup ran from 2026-11-13 to 2026-11-20; git history has its batches and
measurements.

`tools/scan/oddscan.py` counts the oddities (a textual scan; heuristic classes such as `hex-name` and the
magic-number classes have some false positives, which the budget tolerates). `config/oddscan-budget.json`
holds the counts, and `make check-core` fails when a class grows. Vendored sources (`lib/ogg-vorbis`) are
counted apart and never budgeted.

```sh
python3 tools/scan/oddscan.py                          # table: count, files, top files per class
python3 tools/scan/oddscan.py --list --class noinline  # file:line list of one class
python3 tools/scan/oddscan.py --magic [--hints DIR]    # enum and flag candidates, ranked by use
python3 tools/scan/oddscan.py --check                  # fail if a class grew; names the ones that shrank
python3 tools/scan/oddscan.py --write-budget           # lower the budget to the counts
```

The casts are counted by `tools/scan/castscan.py` ([cast-audit.md](cast-audit.md)), unit declarations by
`tools/scan/declscan.py` ([declarations.md](declarations.md)).

## 1. What is left

Counts are the budgets of 2026-11-30 (the budget files have the current ones). The kind says how a row
can be finished: **mechanical** by scripts and readable edits, **needs evidence** only with a reason found
in the code, the game data or `build/reference/`, **kept** on purpose.

| Row | Count | What is left, and why | Kind |
|---|---:|---|---|
| `(void)name;` statements | 3 | reads of an `extern volatile` vblank counter | kept |
| Unit `#define` / `#undef` | 21 / 15 | config defines before includes, MATCH-EXCEPTION macros, Win32 name-clash push/pop pairs, vorbis static names | kept |
| `push_macro` pragmas | 30 | around Windows A/W names; undefine them once in a header instead | mechanical |
| Declarations of other units' functions (declscan D) | 32 | diagnostics in units without headers, declarations whose type differs from the definition | needs evidence |
| Re-declarations (declscan A) | 20 | removable with `declscan.py --fix` unless commented | mechanical |
| Local externs | 1 | | mechanical |
| Duplicate types | 14 | FadeBase (C/C++ split), SDK forward declarations, cross-module layering | needs evidence |
| View types / view uses | 9 / 41 | `NU_POST_*_VIEW` (seen by C code), `PC_SHADER_SLOT`/`RECORD_VIEW`, overlays whose size differs from the record | kept |
| Placeholder fields (`unk_`, `pad_`, `field_0xNN`) | 1,080 | every field that code reads or writes has a name; the rest are gaps nothing touches | needs evidence |
| Address names `fun_`/`dat_` | 4,688 | empty or constant stubs, globals nobody reads, text-table ids that only the game's text file can name | needs evidence |
| Old address-style names (`hex-name`) | 121 | placeholder-like fields and false positives (`Read16`) | needs evidence |
| Casts, all classes | 17,970 | mostly steering, idiomatic and float/int classes ([cast-audit.md](cast-audit.md)) | kept |
| Magic values: states / flags / masks / bounds | 4,301 / 2,568 / 1,036 / 1,576 | counts, colours, character codes, hardware ids, bits with unsettled setters ([magic-values.md](magic-values.md)) | needs evidence |
| `noinline` / `forceinline` / optimizer pragmas | 32 / 13 / 4 | each `noinline` names the caller that would inline it | kept |
| `__fastcall` with a dummy EDX | 2 | emulates `__thiscall` members in C; becomes C++ members | needs evidence |
| `goto` | 380 | they carry the retail block order; restructuring them is not allowed | kept |
| MATCH-EXCEPTION sites | 80 | each one carries its reason | kept |
| `pc-suffix` names | 56 | [pc-names.md](pc-names.md) lists the kept names | kept |
| Section pragmas, `clang-format off`, layout asserts, calls without a prototype | 0 | | done |

Names for placeholder fields and address names (cleanup batch 8) come from data tables, Android and
sibling-build names (`config/sibling-names.csv`, applied with `tools/fix/rename.py`); the cleanup removes
address names rather than inventing them. Where a refix needed an older form, that site carries
`// MATCH-EXCEPTION: <reason>` (SetPodMergeAnims, ConfigureJoystickRanges, the gameapi ClassObject
accessor).

Some fragile functions compiled differently between clean rebuilds of unchanged source, so a
deterministic build environment is open too ([fragile-flips.md](fragile-flips.md)).

## 2. Formatting

`.clang-format` (LLVM base, indent 4, 140 columns) also sets `SeparateDefinitionBlocks: Always`,
`MaxEmptyLinesToKeep: 1`, `InsertBraces`, `RemoveSemicolon` and `InsertNewlineAtEOF`. `SortIncludes` stays
`Never` and `IncludeBlocks` `Preserve`: include order steers VC8 code generation (moving `<string.h>` and
`<stdio.h>` in game.cpp or `<new>` in nushadermanager.cpp changes code). The tree-wide reformat is listed in
`.git-blame-ignore-revs` (`git config blame.ignoreRevsFile .git-blame-ignore-revs`). Formatting is never
turned off; a line over the column limit is acceptable.

## 3. What steers code generation

These look harmless and are not; prove every removal with `make proof`:

- Section pragmas and central data: gone. Every global lives in its owning unit
  ([data-status.md](data-status.md)).
- The number and kind of declarations a unit sees before a function (section 6).
- Include order, `noinline` and `forceinline`, raw-offset casts and the remaining `*_VIEW` overlays.
- Which unit defines a function: VC8 inlines only within a unit ([source-layout.md](source-layout.md)).

## 4. Lint

`make lint` runs clang-tidy with `.clang-tidy` (identifier naming, `google-runtime-int`, every bugprone,
readability, misc, cert and performance check that has no finding, and the clean `clang-diagnostic-*`
classes) on each unit as the Matching build compiles it and again with `SAGA_DEBUG`. MSVC warnings are
counted per code against `config/warning-budget.json`.

Open: the checks that still have findings (`clang-diagnostic-incompatible-pointer-types`, the same as
C4133; `readability-redundant-declaration`; `readability-named-parameter`;
`bugprone-switch-missing-default-case`), then a review of `clang-analyzer-core.NullDereference`,
`bugprone-integer-division` and `misc-unused-parameters`, where some findings are retail bugs to keep with
a reason. Adding `/W3` with `/wd4244 /wd4996` does not change object code and would let more warnings be
budgeted. `readability-magic-numbers` and `readability-braces-around-statements` are not suitable: oddscan
and clang-format do those jobs.

## 5. House rules for enums, flags and bitfields

What VC8 does:

- A named constant (`#define` or enum member) instead of a literal is codegen-neutral. An enum constant
  has type `int`, so a mask `>= 0x80000000` becomes negative and can change unsigned comparisons, shifts and
  divisions; write such masks as `#define NAME 0x80000000u`.
- An enum type is `int`-sized and signed in C and in VC8 C++. Only `i32` fields, locals and parameters can
  become enum-typed without a codegen change; narrower fields keep their width
  (`u8 state; /* enum GAME_STATE */`), and a `u32` field turned into an enum changes unsigned comparisons.
- A bitfield is not codegen-neutral. VC8 narrows read-modify-writes to the byte that holds the bit, stores
  a multi-bit field with `xor r, [m]; and r, mask; xor [m], r` (I26 in [vc8-idioms.md](vc8-idioms.md)), and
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
   hints. A name without evidence is descriptive, never invented to look original. The evidence for each
   named field is in [magic-values.md](magic-values.md).

## 6. Layout comments instead of STATIC_ASSERT

Struct layouts are stated in trailing comments, checked by `tools/scan/layoutcheck.py`; the format is in
[CONTRIBUTING.md](../CONTRIBUTING.md#layout-comments). The 13,127 `STATIC_ASSERT` lines the tree once had are
converted; oddscan's `assert-offsetof-header`, `assert-offsetof-unit` and `assert-sizeof` classes are 0 and
their budget only goes down. `STATIC_ASSERT` itself is defined in
`nu2api/nucore/common.h`.

**Why asserts were not removed blindly.** VC8 numbers every symbol it creates in a translation unit from
one counter; the number shows in local label names (`$submit$136800`). A `STATIC_ASSERT` is a typedef and
costs ids (`offsetof` 3 in C and 4 in C++, `sizeof` 2), as does every other declaration and every distinct
source file a unit opens. A few fragile functions depend on that counter (with a period of about 64 ids),
not on which struct is asserted: removing one assert at the end of the old saga.h changed
`InitGameAfterConfig`, removing 12 to 18 changed `BlockadeRunnerDEjectCreature`. So `STATIC_ASSERT` names
its typedef with `__COUNTER__`, not `__LINE__`, which keeps line shifts from renaming symbols.

**The symbol-id-balancing asserts.** During the conversion the asserts of `AIPATHINFO`
(`gameapi/ai/aisys/aipath.h`) and `AISCRIPTPROCESSSTACK` (`aiscript_types.h`) were kept because together
they cost the 34 C ids that kept `DebrisSetup2`, `BlockadeRunnerDEjectCreature` and `BoulderSpawn` exact,
and `legogame/episodeIV` kept the asserts of two view types for `BlockadeRunnerDEjectCreature`. Those
asserts are no longer in the tree; the comments in the three files that point here mark where they stood. The rule stays: a function
that only matches because of a declaration count is a finding, recorded in
[fragile-flips.md](fragile-flips.md), and the fix is a declaration of the right kind in the right place, not
padding asserts.
