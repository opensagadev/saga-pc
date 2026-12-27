# Initialised data against retail

Code matching cannot see what a table holds: a function that reads
`GameMenuInfo` is exact as long as its relocation names the right address,
whatever the table contains. `tools/decomp.py datadiff` compares the data itself.

## Method

```sh
python3 tools/decomp.py datadiff                     # ranked report (about 80 s)
python3 tools/decomp.py datadiff --symbol MenuInfo --slots
python3 tools/decomp.py datadiff --json report.json
```

For every data symbol that `config/symbols.csv` maps outside `.text`, each
current object that defines it is compared with retail bytes at its address.
Our relocations are resolved by name (mapped symbols get their address,
`$LN` labels their place in the mapped function, and unmapped locals such as
`$SG` strings are compared by the bytes they point to). Retail dwords that land
in `.text`, `.rdata` or `.data` are named by the mapped symbol that contains
them. A C tentative definition (COFF common) is skipped when another object
initialises the symbol, because the linker keeps that one. Each difference gets
a class:

| class | meaning |
|---|---|
| a | function slot NULL in ours, a function in retail |
| b | function pointer to another function, or one where retail has none |
| c | data pointer NULL or to other data |
| e | our extent is truncated, or one side has non-zero bytes past the other's end |
| f | zero-fill (BSS) in ours, initialised in retail, or the reverse |
| d | other scalar bytes |
| g | retail-initialised data that our code references and no object defines |
| u | pointer to an unmapped local that holds pointers itself (not verifiable) |
| p | the extents differ only by zero padding (no behaviour change) |

The tool also lists externals that our objects reference and that neither an
object nor a linked library defines (the build links with `/FORCE:UNRESOLVED`,
so such a reference reads or calls address 0), and initialised data our
objects define that `config/symbols.csv` does not map (never compared).

Rule: a data symbol is compared by its own bytes at its mapped size; a zero gap between two symbols is
part of neither and is not scored (not reproduced and not in the total), only reported as gap bytes.

## Where a global is defined

Each global is defined in the unit among whose data its retail address lies, which is where the original
defined it, also when no code of that unit uses it. The linker writes `.data` and `.bss` object by object in link
order, so the globals of one compiland stand together:

- In `.data` a C++ unit starts with its own copies of the header constants (`__bad_alloc_Message`, `VuVec_X`), so the
  range from one unit's copies to the next is exact. A C unit has no such start.
- `.bss` follows the same unit order. A global between two units there goes to the one whose subject it is.
- Tentative definitions of the C units stand at the end of `.bss` in an order of their own and prove no owner.

The order inside a unit is the order of the definitions, so a global goes next to its retail neighbours. The units that use
it see the module header's declaration. A range with no name, type or reader at all (`dat_XXXXXXXX`) waits in
`src/unreferenced_data.c` ([mapping status](../mapping/status.md#unreferenced-data-srcunreferenced_datac)) until its
owner is known. The wrong owner is not only a matter of tidiness: a static library member is linked in
when its first symbol is referenced, so a misplaced global changes the order of the units.

A `float` or `double` constant in the read-only pool of the literals (`__real@` next to it, one copy for all units) is a
literal in the original. Write it as a literal, not as a named `const` object: the pool lies in `.rdata` in
the order in which the objects first use each value, and a named constant that takes its place moves everything behind it.
Only a value that stands in `.data`, or between one unit's own globals, was a variable.

- The key names and input labels of every language are in
  nu2api/input_key_names.inc, which only nu2api/PCInput.cpp includes: they belong
  to that unit (the empty string literal under I86 in
  [idioms](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md) proves it).

A table goes after the definitions in its unit that its initialiser names, and
the unit includes the module headers those names come from. A definition that
other units' tables still name leaves an `extern` declaration with them (until
the declaration pass moves it into the owner's module header). Initialisers keep
their values; masks, colours and values with the top bit set are written in
hex, and a matrix, vec4, plane or SSE operand that retail keeps 16-aligned
declares `__declspec(align(16))`.

### The order of variables in `.bss`

VC8 orders the external variables of a unit's `.bss` by a hash of their undecorated names, not by definition,
declaration or linkage. Many of our names are not the original ones, so a wrong order inside one unit says nothing about the
owner. The initialisers do keep the order of the definitions: `PCDeviceBackend`, `nu_keyboard_owner` and
`PCNativeWarningDebugState` (nu2api/nuwin32/nuwin32_empty.cpp) stand in the opposite order in `.bss`, which only one
unit can produce.

### Writable tables

`bad_fluff`, `bad_equiv` and `debris_box_corners` stand in `.data` in retail, so they are
not `const`: declared `const`, VC8 folds their values into the users. The same rule holds for any global: one that retail places
in `.data` (0x7ef000 up) is writable, and a `const` on it lets VC8 fold
values that retail loads from memory.

### What `matching.json` covers

`tools/match.py` compares each mapped data symbol with a known size as one
blob after relocation and records only `exact` or `different`. It does not
say why; most `different` rows differ only by alignment padding in the
extent. It does not compare rows without a size, and it compares a C tentative definition as zero
bytes. Two names mapped to one address hide a value difference completely:
`__real@3fb999999999999a` (0.1) and `__real@3fb99999a0000000` (0.1f widened)
shared one address, so five of the seven functions that used the wrong
constant were reported exact.

## Open items

When this page was last measured, one real data difference was left; every other difference was
alignment padding. `python3 tools/decomp.py datadiff` gives the current list. Known open:

- `MenuInfo` (`src/gameapi/gamemenuall.cpp`, class a): slots whose retail functions are not ported yet,
  so those menus have no enter, draw or update step (`--symbol MenuInfo --slots` lists them).
