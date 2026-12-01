# Codebase rules

The source should read like a hand-written codebase and still compile to identical code. These pages
state the rules for that and what is left to do. Most rules are enforced by the scans of
`make check-core`, each held to a budget that may only go down ([CI checks](../ci-checks.md)).

| Page | Rule or topic | Scan |
|---|---|---|
| [cleanup.md](cleanup.md) | oddities a real codebase would not have; enums, flags and bitfields | `tools/scan/oddscan.py` |
| [layout-comments.md](layout-comments.md) | struct layouts in comments instead of asserts | `tools/scan/layoutcheck.py` |
| [headers.md](headers.md) | module headers, where a declaration goes, headers compile alone | `tools/scan/standalone.py` |
| [declarations.md](declarations.md) | file-scope declarations in units (classes A to E) | `tools/scan/declscan.py` |
| [units.md](units.md) | the original compilands and which unit a function belongs to | `tools/unitmap.py` |
| [data.md](data.md) | where a global is defined, how initialised data is compared | `tools/datadiff.py` |
| [casts.md](casts.md) | which casts are needed and which hide a wrong type | `tools/scan/castscan.py` |
| [magic-values.md](magic-values.md) | named field values and their evidence | `tools/fix/magicnames.py` |
| [names.md](names.md) | where a PC marker belongs in a name | `tools/scan/oddscan.py` |
