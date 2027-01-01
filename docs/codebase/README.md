# Codebase rules

These pages explain how the source is organised and the scans that check it. How source is
written is in [the source rules](https://github.com/opensagadev/decomp-tools/blob/main/docs/source-rules.md).

| Page | Rule or topic | Scan |
|---|---|---|
| [cleanup.md](cleanup.md) | oddities a real codebase would not have | `tools/decomp-tools/decomp.py oddscan` |
| [layout-comments.md](layout-comments.md) | struct layouts in comments instead of asserts | `tools/decomp-tools/decomp.py layoutcheck` |
| [headers.md](headers.md) | module headers, where a declaration goes, headers compile alone | `tools/decomp-tools/decomp.py standalone` |
| [declarations.md](declarations.md) | file-scope declarations in units (classes A to E) | `tools/decomp-tools/decomp.py declscan` |
| [units.md](units.md) | the original compilands and which unit a function belongs to | `tools/decomp-tools/decomp.py unitmap` |
| [data.md](data.md) | where a global is defined, how initialised data is compared | `tools/decomp-tools/decomp.py datadiff` |
| [casts.md](casts.md) | which casts are needed and which hide a wrong type | `tools/decomp-tools/decomp.py castscan` |
| [magic-values.md](magic-values.md) | named field values and their evidence | `tools/decomp-tools/decomp.py magicnames` |

## Forms with a meaning here

- Unknown names are `fun_<8 hex digit retail VA>` for functions and `dat_<address>` for data.
- `DECOMP_VALUES_USED(...)` from `src/decomp.h` names values that the generated code shows were used at a point, by code that left
  nothing and that retail does not call.
- Empty debug hooks have the form in [calls-and-hooks.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/calls-and-hooks.md#the-empty-hooks).
- `// MATCH-EXCEPTION:` marks unnatural source that the match needs, with the reason.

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
| No new MSVC warning codes, Matching and Debug | `make check-warnings` | `make check-warnings` |
