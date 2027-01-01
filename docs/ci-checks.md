# House rules enforced by CI

CI runs everything that needs no original files. [build.yml](../.github/workflows/build.yml) has these jobs, side by side:

- `format and lint`, `matches` and `shared tools find mistakes` are the same in every game (`.github/workflows/check.yml`
  in decomp-tools): `make check-source` (format, clang-tidy, project checks and the scans); `make check`,
  `tools/decomp.py results` and `make link`; and `selfcheck`.
- `Debug exe` is this game's own: `make test` (the tool tests), and the Matching and Debug builds with `check-objects`
  and `check-warnings`.

A pull request that changes only documents runs the last one alone.

| rule | checked by | run locally |
|---|---|---|
| Formatting follows [.clang-format](../.clang-format); never write `// clang-format off` | `make fmt-check` | `make fmt` |
| No clang-tidy finding ([.clang-tidy](../.clang-tidy)) | `make lint` | `tools/decomp.py tidy src/FILE` |
| Units declare no other unit's functions or data: declare in the owner's header ([declarations.md](codebase/declarations.md)) | declscan | `python3 tools/decomp.py declscan --list` |
| No oddities: pragmas, `goto`, `register`, `volatile`, `__cdecl`, commented-out code ([cleanup.md](codebase/cleanup.md)) | oddscan | `python3 tools/decomp.py oddscan --list --class NAME` |
| No casts above the ceilings: redundant casts, duplicate or view types, `other` ([casts.md](codebase/casts.md)) | castscan | `python3 tools/decomp.py castscan --stats` |
| Sizes and counts are `sizeof(x)` or `sizeof(a) / sizeof(a[0])`, not a number | castscan `size-literal` | `python3 tools/decomp.py sizeofnames --dry-run` |
| A literal is written where it is used; a named constant needs a meaning beyond its text | literalscan | `python3 tools/decomp.py literalscan --list` |
| Floating literals in their shortest form: `0.1f`, not `0.10000000149011612f` | floatlit | `python3 tools/decomp.py floatlit --fix` |
| No Android, iOS or OpenGL in `src/`; `src/decomp.h` holds no game type | oddscan | `python3 tools/decomp.py oddscan --list --class other-platform` |
| Headers start with `#pragma once`, never an include guard | `tools/check.py` | `python3 tools/check.py` |
| Every module header compiles on its own, as C and as C++ ([headers.md](codebase/headers.md)) | standalone | `python3 tools/decomp.py standalone HEADER` |
| Struct layouts are stated in [layout comments](codebase/layout-comments.md) | layoutcheck | `python3 tools/decomp.py layoutcheck` |
| No new MSVC warning codes, Matching and Debug | `make check-warnings` | `make build check-warnings` |
| What `matching.json` calls exact is exact, and no recorded hash of the original changes ([workflow.md](workflow.md#the-matching-report-on-pull-requests)) | `make check` | `make check` |
| `matching.json`, compiled and compared anew, comes out as it is in the repository, and so do the README numbers and `docs/badges/` | `tools/decomp.py results` | `tools/decomp.py results` |
| The matching tools still find a wrong byte, a wrong address and a wrong hash, also in a new version of decomp-tools. Runs only when the version of decomp-tools changes | selfcheck | `python3 tools/decomp.py selfcheck` |
| Every object builds and the tool tests pass | `make check-objects`, `make test` | the same |

`make proof` adds what needs the original executable, so CI does not run it: no exact function or data may be lost (in CI, a pull request fails when a function is no longer exact, and the matching report lists it).

## Ceilings and report counters

Each scan counts its classes against a budget file in `config/` (`*-budget.json`). The file has two
sections:

- `ceilings`: forms the rules ban or discourage. A count above its ceiling fails. A class in neither
  section is a ceiling of 0. Raising one needs the project
  owner's agreement; edit its value in the pull request and say why.
- `report`: counts that rise with ordinary porting work (address names, magic numbers, most cast classes).
  They are printed and never fail.

When a count falls below its ceiling, the scan prints the command that lowers it (`--write-budget`, or
`make lower-warning-budget`); lower it in the same change. `make stats` prints every counter of the last
checks in one table.

Remove temporary files, object copies and compiler experiments when their task no longer needs them.
