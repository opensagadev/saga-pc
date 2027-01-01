# Codebase rules

These pages explain how the source is organised and the scans that check it. The allowed and banned
source forms are in [the source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md) and [below](#source-rules-of-this-repository).

| Page | Rule or topic | Scan |
|---|---|---|
| [cleanup.md](cleanup.md) | oddities a real codebase would not have; enums, flags and bitfields | `tools/decomp.py oddscan` |
| [layout-comments.md](layout-comments.md) | struct layouts in comments instead of asserts | `tools/decomp.py layoutcheck` |
| [headers.md](headers.md) | module headers, where a declaration goes, headers compile alone | `tools/decomp.py standalone` |
| [declarations.md](declarations.md) | file-scope declarations in units (classes A to E) | `tools/decomp.py declscan` |
| [units.md](units.md) | the original compilands and which unit a function belongs to | `tools/decomp.py unitmap` |
| [data.md](data.md) | where a global is defined, how initialised data is compared | `tools/decomp.py datadiff` |
| [casts.md](casts.md) | which casts are needed and which hide a wrong type | `tools/decomp.py castscan` |
| [magic-values.md](magic-values.md) | named field values and their evidence | `tools/decomp.py magicnames` |
| [names.md](names.md) | where a PC marker belongs in a name | `tools/decomp.py oddscan` |

## Source rules of this repository

These add to [the source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md).

- Banned too: constant-first comparisons (`0 == x`), and every `__declspec(noinline)` and `__forceinline`, also on a stand-in. The
  original had none; the compiler decided per call site ([inlining.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/inlining.md)).
- A cast with no effect on the code is removed, except an explicit narrowing cast on an assignment or argument
  (`u8 b = (u8)value;`), which is ordinary source and may stay. A cast, declaration or reference whose only effect is to shift the
  unit's symbol numbers ([symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md)) is banned.
- `goto` statements, inlining marks and symbol-number casts that are already in the tree stay until their function or unit is reworked.
  Do not add new ones. `tools/decomp-tools/decomp.py oddscan --list --class goto` lists the first.
- Unavoidable unnatural source that is already in the tree carries `// MATCH-EXCEPTION:` with the reason. A new one needs the project
  owner's agreement; go on with other work while you wait.
- Write sizes and counts as `sizeof(x)` or `sizeof(a) / sizeof(a[0])`. There is no `ARRAY_COUNT` macro.
- Unknown names are `fun_<8 hex digit retail VA>` for functions and `dat_<address>` for data. An invented descriptive name may carry a
  `Pc` suffix ([names.md](names.md)).
- State the offsets of fields in [layout comments](layout-comments.md).
- Write function statics that the original zero-initialised with an explicit `= 0` or `= {0}` too. Never zero an automatic local to
  hide an uninitialised read the original had.
- Empty debug hooks are written in the form of [calls-and-hooks.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/calls-and-hooks.md#the-empty-hooks).
- Values that the generated code shows were used at a point, by code that left nothing and that retail does not call, are named with
  `DECOMP_VALUES_USED(...)` from `src/decomp.h`, with no mark at the call. Never invent a print function or a format text for it.

## What CI checks

Each scan also runs alone, as `tools/decomp-tools/decomp.py SCAN`. How its limits work is in [the checks](https://github.com/opensagadev/decomp-tools/blob/main/docs/ci-checks.md).

| rule | checked by | run locally |
|---|---|---|
| Units declare no other unit's functions or data: declare in the owner's header ([declarations.md](declarations.md)) | declscan | `declscan --list` |
| No oddities: pragmas, `goto`, `register`, `volatile`, `__cdecl`, commented-out code ([cleanup.md](cleanup.md)) | oddscan | `oddscan --list --class NAME` |
| No casts above the ceilings: redundant casts, duplicate or view types, `other` ([casts.md](casts.md)) | castscan | `castscan --stats` |
| Sizes and counts are `sizeof`, not a number | castscan `size-literal` | `sizeofnames --dry-run` |
| A literal is written where it is used; a named constant needs a meaning beyond its text | literalscan | `literalscan --list` |
| Floating literals in their shortest form: `0.1f`, not `0.10000000149011612f` | floatlit | `floatlit --fix` |
| No Android, iOS or OpenGL in `src/`; `src/decomp.h` holds no game type | oddscan | `oddscan --list --class other-platform` |
| Headers start with `#pragma once`, never an include guard | `tools/check.py` | `python3 tools/check.py` |
| Every module header compiles on its own, as C and as C++ ([headers.md](headers.md)) | standalone | `standalone HEADER` |
| Struct layouts are stated in [layout comments](layout-comments.md) | layoutcheck | `layoutcheck` |
| No new MSVC warning codes, Matching and Debug | `make check-warnings` | `make build check-warnings` |
