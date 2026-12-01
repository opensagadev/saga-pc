# House rules enforced by CI

CI runs everything that needs no original files: `make check-core` (project
checks, the scans and the tool tests), `make lint` in four shards, and the
Matching and Debug builds with `check-objects` and `check-warnings`.

| rule | checked by | run locally |
|---|---|---|
| Formatting follows [.clang-format](../.clang-format); the Ogg Vorbis sources keep [their own style](../config/clang-format-vendored). Never turn formatting off (`// clang-format off`): leave a line over the column limit as it is | `make lint` | `make format` rewrites `src/` |
| No clang-tidy finding ([.clang-tidy](../.clang-tidy) and the clean compiler warning classes), Matching and `SAGA_DEBUG` view of each unit | `make lint` | `python3 tools/check.py --tidy` (`--matching-only` is quicker); passes are cached in `build/lint/` |
| No new file-scope prototypes or `extern`s in units ([declarations.md](codebase/declarations.md)): declare in the owner's header | `make check-core` | `python3 tools/scan/declscan.py --list --classes D` |
| No new oddities ([cleanup.md](codebase/cleanup.md): section pragmas, `noinline`, address names, magic numbers, mid-file `#include`s, very long functions, commented-out code, `NOLINT`, ...) | `make check-core` | `python3 tools/scan/oddscan.py --list --class NAME` |
| No new casts beyond the budget per cause ([casts.md](codebase/casts.md)) | `make check-core` | `python3 tools/scan/castscan.py --stats` |
| No attributes the code does not need: no explicit `__cdecl` or `__thiscall` on members; `__stdcall` only where a Win32, COM, SDK or retail callback ABI needs it; `__declspec(align)`, `noreturn`, `dllimport`, `__restrict` only where the object code or an SDK header needs them | `make check-core` (oddscan) | `python3 tools/scan/oddscan.py --list --class stdcall` |
| Write a literal where it is used, not a `static const char Name[] = "..."` or `const f32 Name = 0.5f` that only names it; VC8 pools literals anyway. A named constant needs a meaning beyond its text; exceptions with a reason go in [config/literalscan-keep.csv](../config/literalscan-keep.csv) | `make check-core` | `python3 tools/scan/literalscan.py --list`; `--fix` |
| Sizes and counts are `sizeof(x)` or `sizeof(a) / sizeof(a[0])`, not a number and not an `ARRAY_COUNT` macro | review; `castscan` counts `size-literal` | `python3 tools/fix/sizeofnames.py --dry-run` |
| This is the PC game: no Android, iOS or OpenGL in `src/` paths, identifiers or comments | `make check-core` (oddscan `other-platform`) | `python3 tools/scan/oddscan.py --list --class other-platform` |
| Floating literals in their shortest form: `0.1f`, not `0.10000000149011612f` | `make check-core` | `python3 tools/scan/floatlit.py --fix` |
| `src/decomp.h` holds decompilation scaffolding only, never a game type | `make check-core` (oddscan `decomp-type`) | `python3 tools/scan/oddscan.py --list --class decomp-type` |
| One declarator per declaration (`u32 a : 2;` and `u32 b : 1;`) | `make lint`, `make check-core` | `python3 tools/fix/onedecl.py --fix`, then `make format` |
| Headers start with `#pragma once`, never an include guard | `make check-core` | `python3 tools/check.py` |
| Every module header compiles on its own, as C and as C++ ([headers.md](codebase/headers.md)) | `make check-core` | `python3 tools/scan/standalone.py HEADER` |
| Struct layouts are stated in [layout comments](codebase/layout-comments.md) | `make check-core` | `python3 tools/scan/layoutcheck.py` |
| No new MSVC warnings (distinct per code, Matching and Debug) | `make check-warnings` | `make build check-warnings`; report in `build/warnings.json` |

Each count has a budget in `config/` (`oddscan-budget.json`,
`declscan-budget.json`, `castscan-budget.json`, `literalscan-budget.json`,
`standalone-budget.json`, `warning-budget.json`). A count above its budget
fails; a count below it is reported with the command that lowers it. Lower the
budget in the same change that removed the findings (`--write-budget` on the
scan, or `make lower-warning-budget`). Budgets only go down:
`python3 tools/scan/budget.py --guard` compares them with the merge base of
`origin/main` and fails on a raise, unless the change adds a line
`FILE KEY NEW-VALUE REASON` to [config/budget-raises.txt](../config/budget-raises.txt)
for a reviewed exception.

Remove temporary files, object copies and compiler experiments when their task
no longer needs them.
