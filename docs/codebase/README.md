# Codebase rules

These pages explain how the source is organised and the scans that check it. The allowed and banned
source forms are in [the source rules](../source-rules.md); what CI enforces is in
[CI checks](../ci-checks.md).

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
