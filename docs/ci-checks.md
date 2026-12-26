# House rules enforced by CI

CI runs everything that needs no original files: `make check-core` (project checks, the scans and the
tool tests), `make lint` in four shards, the Matching and Debug builds with `check-objects` and
`check-warnings`, and `make stats`.

| rule | checked by | run locally |
|---|---|---|
| Formatting follows [.clang-format](../.clang-format); never write `// clang-format off` | `make lint` | `make format` |
| No clang-tidy finding ([.clang-tidy](../.clang-tidy)), Matching and `SAGA_DEBUG` view of each unit | `make lint` | `python3 tools/check.py --tidy` |
| Units declare no other unit's functions or data: declare in the owner's header ([declarations.md](codebase/declarations.md)) | declscan | `python3 tools/decomp.py declscan --list` |
| No oddities: pragmas, `goto`, `register`, `volatile`, `__cdecl`, commented-out code ([cleanup.md](codebase/cleanup.md)) | oddscan | `python3 tools/decomp.py oddscan --list --class NAME` |
| No casts above the ceilings: redundant casts, duplicate or view types, `other` ([casts.md](codebase/casts.md)) | castscan | `python3 tools/decomp.py castscan --stats` |
| Sizes and counts are `sizeof(x)` or `sizeof(a) / sizeof(a[0])`, not a number | castscan `size-literal` | `python3 tools/decomp.py sizeofnames --dry-run` |
| A literal is written where it is used; a named constant needs a meaning beyond its text | literalscan | `python3 tools/decomp.py literalscan --list` |
| Floating literals in their shortest form: `0.1f`, not `0.10000000149011612f` | floatlit | `python3 tools/decomp.py floatlit --fix` |
| No Android, iOS or OpenGL in `src/`; `src/decomp.h` holds no game type | oddscan | `python3 tools/decomp.py oddscan --list --class other-platform` |
| Headers start with `#pragma once`, never an include guard | `tools/check.py` | `python3 tools/check.py` |
| `config/functions-open.csv` has one row per differing function of `matching.json`, each cell at most 600 characters | `tools/check.py` | `make match` |
| Every module header compiles on its own, as C and as C++ ([headers.md](codebase/headers.md)) | standalone | `python3 tools/decomp.py standalone HEADER` |
| Struct layouts are stated in [layout comments](codebase/layout-comments.md) | layoutcheck | `python3 tools/decomp.py layoutcheck` |
| No new MSVC warning codes, Matching and Debug | `make check-warnings` | `make build check-warnings` |
| Every object builds and the tool tests pass | `make check-objects`, `make check-core` | `make test` |

`make proof` adds two rules that need the original executable, so CI does not run them: a differing function
whose structural distance rose fails unless `ALLOW_STRUCTURE=1`, and a differing function whose report row changed
fails unless its `tried` or `lead` in `config/functions-open.csv` changed too (not required when more than 40 changed).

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
