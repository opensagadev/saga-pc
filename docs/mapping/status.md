# Mapping status: what the map covers

A byte of the original is mapped when a sized row of [`config/symbols.csv`](../../config/symbols.csv) covers it. This
page says what that means and how the other bytes are classified. The format and
naming rules of the map are in [symbols.md](symbols.md).

`tools/decomp-tools/decomp.py unmapped` classifies the bytes. It reads only the retail executable, the map and the pinned
runtime and SDK archives:

```sh
tools/decomp-tools/decomp.py unmapped                 # bytes per class and section
tools/decomp-tools/decomp.py unmapped --markdown      # the same as a Markdown table
tools/decomp-tools/decomp.py unmapped --list CLASS    # the ranges of one class
tools/decomp-tools/decomp.py unmapped --worklist      # unmapped code and data bytes per original compiland
tools/decomp-tools/decomp.py unmapped --check         # re-derive every derivable map row from retail
tools/decomp-tools/decomp.py unmapped --write KIND    # add the provable rows of one kind (see --help)
```

## What counts as mapped

"Mapped" means identified: an address, a linker name and a complete extent. It does not mean compiled
or matched; the exact badge in the README measures that. Its total is every byte of code and data in the original's file but the padding
between mapped extents and the tables that the linker makes (`compare/share.py` in decomp-tools), so a byte that no row covers counts as not matched.

Several units can emit the same inline function or template. The linker keeps the first copy in link
order (`tools/decomp-tools/decomp.py linkorder`) and drops the others. The row's `unit` says whose copy it is.

String literal rows (`??_C@`) get their size from the name: the MSVC literal name encodes the length and a
CRC of the bytes, and the size is checked against retail.

Alignment fill between two known extents is padding when a rule proves it. In `.text`:
int3/nop filler that is shorter than the alignment of the start it ends on, at
most 16 (functions start on 16-byte boundaries, runtime assembler and import thunks on
smaller ones). In data: zero bytes, fewer than the alignment of the next extent (4 bytes, or
the alignment of the section that defines it).

**What verifies a mapped byte.** `check.py` only checks that a row lies in the
image and does not cross `.text`; a sized row counts as mapped whether or not
anything proves its extent. That is the map's convention (identification
before source), and most rows come from reference symbol data with no
mechanical proof. Two checks cover the rows that can be proven:

- `check.py` (original-free) rejects a `??_C@`, `__real@` or `__xmm@` row whose
  size contradicts the size its name encodes.
- `decomp.py unmapped --check` (needs retail) re-derives every `??_C@` row (length,
  CRC, terminator), every `__real@` row (value; a wrong name may only alias the
  correct one, as `__real@3fb999999999999a` does for a `0.1f` widened to
  double), the PE-structure rows, the archive-member data layout and the C++
  EH table sizes. It fails on any contradiction.

## Code rows by evidence class

Every row that bounded or named a previously unmapped `.text` range is recorded with its evidence in
[`config/code-evidence.csv`](../../config/code-evidence.csv) (`tools/mapping/codemap.py`;
`codemap.py --worklist` summarises it per compiland). The classes, strongest evidence first:

| Class | Evidence |
| --- | --- |
| owner extension | the mapped function's own branches or jump tables reach past its mapped end (`decomp.py unmapped --functions`, `--write owner-extents`) |
| `libmatch` | masked bytes of a pinned runtime member, placed by object order, by tiling between placed neighbours of the same member (or from the mapped code before its first one), or where its relocations point at names the map already binds; byte-exact after relocation |
| `copy` | byte-identical (near calls masked) to a known header-static helper (`VuVecMake`, `Fabs`, `VuVecCopy`, `NuFdiv`, ...); named per compiland |
| `compiler` | `.CRT$XC` initializers and the `atexit` destructors they register; `??__E`/`??__F` names where the stub passes its object as `this` |
| `sibling` | the sibling build has one function of that name between the same named neighbours of the same file, and at least one content signal agrees; C++ compilands get proposals only |
| `extent` | decoded extent only (recursive descent from fill-delimited starts, jump and index tables followed) |

A second copy of one header-static helper inside one layout row proves a compiland boundary: each
translation unit emits its own copy once. `tools/mapping/layoutscan.py` uses this as a marker.

## Unreferenced data

Ranges that no mapped function reads (no decoded operand of mapped code points into them) and no mapped
table points into have nothing that tells their type or name. The unit whose data stands on both sides
defines each of them under its original address (`dat_XXXXXXXX`) with the original bytes. Zero fill
that an alignment explains stays out (it is padding).

`tools/decomp-tools/decomp.py unmapped --worklist` lists the unmapped code and data bytes per original compiland, with
the compilands whose mapped code references each range; `--list "unknown data, referenced"` and
`--list "zero-fill/BSS, referenced"` give the ranges themselves.
