# Mapping status: what the map covers

The README's mapping badges count bytes of the original sections that a sized row of
[`config/symbols.csv`](../../config/symbols.csv) (or a typed data member in `matching.json`) covers. This
page says what the numbers measure and how the bytes they do not cover are classified. The format and
naming rules of the map are in [symbols.md](symbols.md).

`tools/unmapped.py` classifies the bytes. It reads only the retail executable, the map and the pinned
runtime and SDK archives:

```sh
python3 tools/unmapped.py                 # bytes per class and section
python3 tools/unmapped.py --markdown      # the same as a Markdown table
python3 tools/unmapped.py --list CLASS    # the ranges of one class
python3 tools/unmapped.py --worklist      # unmapped code and data bytes per original compiland
python3 tools/unmapped.py --check         # re-derive every derivable map row from retail
python3 tools/unmapped.py --write KIND    # add the provable rows of one kind (see --help)
```

## What the README numbers measure

| Badge | Numerator | Denominator |
| --- | --- | --- |
| fuzzy code match | objdiff's fuzzy match of each original function, weighted by its original size; unported and unidentified code count as 0 (the same definition as the Android decompilation's whole-binary objdiff fuzzy match) | all original code: `.text` without alignment padding and without the data stored in it |
| exact code match | byte-identical functions after relocation, plus the alignment padding that follows an exact function | original `.text` |
| functions (under exact) | byte-identical functions (`matched_functions`) | all mapped functions (`mapped_functions`); counts functions, not bytes, so a large function with one differing instruction costs as much as a small one |
| instructions (under exact) | objdiff's fuzzy match of each compiled function, weighted by its size (`objdiff_fuzzy_percent`); about the share of instructions that line up | the original code of the functions we compile (`objdiff_total_code`) |
| mapped code | union of sized map rows in `.text`, plus proven alignment padding between known extents (the padding is about 3.3 % of the section; the README row says so) | original `.text` (VirtualSize) |
| mapped file-backed data | union of sized map rows and typed data members in the raw-data part of `.rdata` and `.data`, plus proven zero padding between known extents | file-backed `.rdata` + `.data` |
| mapped zero-fill/BSS | the same union in the zero-filled tail of `.data` | VirtualSize minus raw size of `.data` |
| named code | mapped function bytes whose row has an identified name (`mapping_code_named_bytes`) | mapped function bytes without padding: named plus address-named (`fun_XXXXXXXX`, `mapping_code_address_named_bytes`); the row's text gives the address-named rest. The report keeps `mapping_code_named_percent` over original `.text` |
| reproduced file-backed data | file-backed bytes our objects define exactly plus bytes pinned library members provide exactly ([Reproduced data](#reproduced-data)) | file-backed `.rdata` + `.data` |

"Mapped" means identified: an address, a linker name and a complete extent. It does not mean compiled
or matched; the exact badge measures that.

String literal rows (`??_C@`) get their size from the name: the MSVC literal name encodes the length and a
CRC of the bytes, and the size is checked against retail.

The mapped badges count alignment fill that a rule proves, the way the exact badge does. In `.text`:
int3/nop filler between two known extents that is shorter than the alignment of the start it ends on, at
most 16 (`match.pads_to`: functions start on 16-byte boundaries, runtime assembler and import thunks on
smaller ones; `match.padding_runs`). In file-backed data: fewer than 4 zero bytes between two known extents,
ending where the next one starts on a 4-byte boundary (`match.data_padding_runs`). The symbol-only numbers
are in the report as `mapping_<kind>_percent`; the badges use `mapping_<kind>_with_padding_percent`.

**What verifies a mapped byte.** `check.py` only checks that a row lies in the
image and does not cross `.text`; a sized row counts as mapped whether or not
anything proves its extent. That is the map's convention (identification
before source), and most rows come from reference symbol data with no
mechanical proof. Two checks cover the rows that can be proven:

- `check.py` (original-free) rejects a `??_C@`, `__real@` or `__xmm@` row whose
  size contradicts the size its name encodes.
- `unmapped.py --check` (needs retail) re-derives every `??_C@` row (length,
  CRC, terminator), every `__real@` row (value; a wrong name may only alias the
  correct one, as `__real@3fb999999999999a` does for a `0.1f` widened to
  double), the PE-structure rows, the archive-member data layout and the C++
  EH table sizes. It fails on any contradiction.

The data badges are not a statement about compiled data: `matched_data_region_bytes` in `matching.json`
is that number.

## Code rows by evidence class

Every row that bounded or named a previously unmapped `.text` range is recorded with its evidence in
[`config/code-evidence.csv`](../../config/code-evidence.csv) (`tools/mapping/codemap.py`;
`codemap.py --worklist` summarises it per compiland). The classes, strongest evidence first:

| Class | Evidence |
| --- | --- |
| owner extension | the mapped function's own branches or jump tables reach past its mapped end (`unmapped.py --functions`, `--write owner-extents`) |
| `libmatch` | masked bytes of a pinned runtime member, placed by object order, by tiling between placed neighbours of the same member, or where its relocations point at names the map already binds; byte-exact after relocation |
| `copy` | byte-identical (near calls masked) to a known header-static helper (`VuVecMake`, `Fabs`, `VuVecCopy`, `NuFdiv`, ...); named per compiland |
| `compiler` | `.CRT$XC` initializers and the `atexit` destructors they register; `??__E`/`??__F` names where the stub passes its object as `this` |
| `sibling` | the sibling build has one function of that name between the same named neighbours of the same file, and at least one content signal agrees; C++ compilands get proposals only |
| `extent` | decoded extent only (recursive descent from fill-delimited starts, jump and index tables followed) |

A second copy of one header-static helper inside one layout row proves a compiland boundary: each
translation unit emits its own copy once. `tools/mapping/layoutscan.py` uses this as a marker.

## Reproduced data

"Mapped" says a byte belongs to a known extent; it says nothing about whether the build produces it.
`match.py` therefore also reports `reproduced_<kind>_*` for file-backed data (`.rdata` plus the initialised
part of `.data`) and zero-fill/BSS. Each byte counts in the first class that holds it:

| Class | Meaning |
| --- | --- |
| exact | defined by our objects and equal to retail (`tools/datadiff.py` class `=`; for zero-fill: defined with the right size) |
| library | provided by a pinned archive member whose whole section is proven in place (`unmapped.library_layout`: bytes equal after relocation, or unique bytes in retail, or retail zero for BSS) |
| different, padding only | defined by us; datadiff class `p` (our extent has extra zero padding) |
| different | defined by us with a real difference (datadiff classes a-f, u) |
| identified, defined nowhere | mapped, but no object or pinned member defines it |
| proven padding | alignment fill between known extents |
| unidentified | not mapped |

**Reproduced** is exact plus library. The README shows the file-backed number.

The comparison is datadiff's: it compares every current object definition slot by slot and names
pointers, so a pointer to an unmapped local compares by the bytes it points to. It is authoritative where it
disagrees with the blob comparison of the data rows in `matching.json`
(`progress.reproduced_data_comparison`).

## Unreferenced data: `src/unreferenced_data.c`

Ranges that no mapped function reads (no decoded operand of mapped code points into them) and no mapped
table points into have nothing that tells their type, name or owning unit. `src/unreferenced_data.c`
defines each of them once under its original address (`dat_XXXXXXXX`) with the original bytes. Zero-fill
ranges shorter than 16 bytes stay out (they are probably padding). A pointer to a string literal is its own
`const char *` variable, so the literal is shared with the code that owns it; tables that point to anything
else stay unmapped. Ranges were selected by decoded references, not by byte patterns, since float and
integer constants can look like addresses. Move a range to its real unit, with its name and type, once a
function that uses it is recovered.

`python3 tools/unmapped.py --worklist` lists the unmapped code and data bytes per original compiland, with
the compilands whose mapped code references each range; `--list "unknown data, referenced"` and
`--list "zero-fill/BSS, referenced"` give the ranges themselves.
