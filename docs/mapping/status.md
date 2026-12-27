# Mapping status: what the map covers

The README's mapping numbers count bytes of the original sections that a sized row of
[`config/symbols.csv`](../../config/symbols.csv) (or a typed data member in `matching.json`) covers. This
page says what the numbers measure and how the bytes they do not cover are classified. The format and
naming rules of the map are in [symbols.md](symbols.md).

`tools/decomp.py unmapped` classifies the bytes. It reads only the retail executable, the map and the pinned
runtime and SDK archives:

```sh
python3 tools/decomp.py unmapped                 # bytes per class and section
python3 tools/decomp.py unmapped --markdown      # the same as a Markdown table
python3 tools/decomp.py unmapped --list CLASS    # the ranges of one class
python3 tools/decomp.py unmapped --worklist      # unmapped code and data bytes per original compiland
python3 tools/decomp.py unmapped --check         # re-derive every derivable map row from retail
python3 tools/decomp.py unmapped --write KIND    # add the provable rows of one kind (see --help)
```

## What the README numbers measure

| Number | Numerator | Denominator |
| --- | --- | --- |
| fuzzy code match | objdiff's fuzzy match of each original function, weighted by its original size; unported and unidentified code count as 0 (the Android decompilation's whole-binary objdiff fuzzy match, except that the import thunks are left out here) | all original code: `.text` without alignment padding, the data stored in it and the import thunks, which no object holds |
| exact code match | byte-identical functions after relocation, the alignment padding that follows an exact function, and the exact data stored in `.text` (`exact_match_bytes`). All or nothing per function: one differing instruction in a 6 KB function costs all 6 KB. Linked library code counts | original `.text` without the import thunks and the padding after them (`exact_match_total_bytes`): the linker writes those from the import libraries, no object holds them. The number reads 100 when nothing differs. `matching_with_padding_percent` keeps the older measure over all of `.text` |
| game functions (in the details) | game functions that are byte-identical (`exact_game_functions`) | all game functions (`game_functions`); counts functions, not bytes. A function is an address with a sized map row: an alias on the same address and a row without a size do not count again. Game functions are the ones no unit under `lib/` provides; the README sentence gives how many differ and how many have no source yet. The library functions (`library_functions`: the compiler's runtime, the SDK objects, Ogg/Vorbis) are linked or built from their own source, so they say nothing about the decompilation |
| whole exe match | bytes of our linked executable that are the same as the original's at the same place in the file (`executable_matched_bytes`, `compare/layout.py` in decomp-tools). The addresses inside the code count, so data that stands somewhere else also makes the code that uses it different | the whole file with headers and resources, without the time of the build and the checksum, which change with every link (`executable_bytes`). It is measured only when the link has the resources, which needs Wine; without them the committed number stays |
| layout match (printed by `match.py`, not in the README) | functions of the original whose next function is the same one at the same distance in our linked executable (`layout_matched_functions`, from the linker's map; `compare/layout.py` too) | all function addresses with a size, but the last (`layout_functions`). The other code numbers compare functions one by one and say nothing about the executable as a whole; here a function out of order, an extra one and a missing one each break a pair. At 100 every function has the original's address |
| mapped code | union of sized map rows in `.text`, plus proven alignment padding between known extents (the padding is about 3.3 % of the section) | original `.text` (VirtualSize) |
| mapped file-backed data | union of sized map rows and typed data members in the raw-data part of `.rdata` and `.data`, plus proven zero padding between known extents | file-backed `.rdata` + `.data` |
| mapped zero-fill/BSS | the same union in the zero-filled tail of `.data` | VirtualSize minus raw size of `.data` |
| named code | mapped function bytes whose row has an identified name (`mapping_code_named_bytes`) | mapped function bytes without padding: named plus address-named (`fun_XXXXXXXX`, `mapping_code_address_named_bytes`); the README sentence gives the number of address-named functions, which are small, so their share by count is larger than by size. The report keeps `mapping_code_named_percent` over original `.text` |
| reproduced file-backed data | file-backed bytes our objects define exactly, bytes pinned library members provide exactly and equal tables of the linker ([Reproduced data](#reproduced-data)) | file-backed `.rdata` + `.data` without the proven padding between known extents (`reproduced_file_backed_data_total_bytes`), unlike the mapped number, which counts that padding |

The three code measures do not share one total, so they do not add up: the fuzzy match leaves padding and
text data out, the exact match counts both, and the function row counts functions. `objdiff_fuzzy_percent` in the report is objdiff's own total over the compiled functions,
where a copy that several units emit counts once per unit; the README does not show it.

Several units can emit the same inline function or template. The linker keeps the first copy in link
order (`tools/decomp.py linkorder`) and drops the others, so only the kept copy is scored. A dropped copy that differs
is listed in its row as `dropped_copies_differ`. Data has to match in every copy.

A badge shows 100.000 only when nothing is missing; a value that would round up to it reads 99.999. The
README sentences cut their numbers off after two decimals for the same reason.

"Mapped" means identified: an address, a linker name and a complete extent. It does not mean compiled
or matched; the exact badge measures that.

String literal rows (`??_C@`) get their size from the name: the MSVC literal name encodes the length and a
CRC of the bytes, and the size is checked against retail.

The mapped numbers count alignment fill that a rule proves, the way the exact badge does. In `.text`:
int3/nop filler between two known extents (code, import thunks or data stored there) that is shorter than the alignment of the start it ends on, at
most 16 (`match.pads_to`: functions start on 16-byte boundaries, runtime assembler and import thunks on
smaller ones; `match.padding_runs`). In data: zero bytes between two known extents, fewer than the alignment of the next one (4 bytes, or
the alignment of the section that defines it, `unmapped.data_alignments`; `match.data_padding_runs`). The symbol-only numbers
are in the report as `mapping_<kind>_percent`; the README uses `mapping_<kind>_with_padding_percent`.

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

The data numbers are not a statement about compiled data: `matched_data_region_bytes` in `matching.json`
is that number.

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

## Reproduced data

"Mapped" says a byte belongs to a known extent; it says nothing about whether the build produces it.
`match.py` therefore also reports `reproduced_<kind>_*` for file-backed data (`.rdata` plus the initialised
part of `.data`) and zero-fill/BSS. Each byte counts in the first class that holds it:

| Class | Meaning |
| --- | --- |
| exact | defined by our objects and equal to retail (`tools/decomp.py datadiff` class `=`; for zero-fill: defined with the right size) |
| library | provided by a pinned archive member whose whole section is proven in place (`unmapped.library_layout`: bytes equal after relocation, or unique bytes in retail, or retail zero for BSS) |
| linker | made by the linker and equal in our linked executable: import tables by DLL and function order, the exception handler table and the load configuration by function name, the debug record without its time stamp and identity (`unmapped.linked_structures`; only `match.py --update` reads the executable) |
| different, padding only | defined by us; datadiff class `p` (our extent has extra zero padding) |
| different | defined by us with a real difference (datadiff classes a-f, u) |
| identified, defined nowhere | mapped, but no object or pinned member defines it |
| proven padding | alignment fill between known extents |
| unidentified | not mapped |

**Reproduced** is exact plus library plus linker. The README shows the file-backed number.

The comparison is datadiff's: it compares every current object definition slot by slot and names
pointers, so a pointer to an unmapped local compares by the bytes it points to. It is authoritative where it
disagrees with the blob comparison of the data rows in `matching.json`
(`progress.reproduced_data_comparison`).

## Unreferenced data: `src/unreferenced_data.c`

Ranges that no mapped function reads (no decoded operand of mapped code points into them) and no mapped
table points into have nothing that tells their type, name or owning unit. `src/unreferenced_data.c`
defines each of them once under its original address (`dat_XXXXXXXX`) with the original bytes. Zero fill
that an alignment explains stays out (it is padding). A pointer to a string literal is its own
`const char *` variable, so the literal is shared with the code that owns it; tables that point to anything
else stay unmapped. Ranges were selected by decoded references, not by byte patterns, since float and
integer constants can look like addresses. Move a range to its real unit, with its name and type, once a
function that uses it is recovered. A range with globals of one unit on both sides belongs to that unit even
without a reader: it is defined there, and the unit's symbol numbers are then
right for functions like `NuRndrParticleGroup` (exact with them).

`python3 tools/decomp.py unmapped --worklist` lists the unmapped code and data bytes per original compiland, with
the compilands whose mapped code references each range; `--list "unknown data, referenced"` and
`--list "zero-fill/BSS, referenced"` give the ranges themselves.
