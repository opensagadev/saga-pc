# Initialised data against retail

Code matching cannot see what a table holds: a function that reads
`GameMenuInfo` is exact as long as its relocation names the right address,
whatever the table contains. `tools/datadiff.py` compares the data itself.

## Method

```sh
python3 tools/datadiff.py                     # ranked report (about 80 s)
python3 tools/datadiff.py --symbol MenuInfo --slots
python3 tools/datadiff.py --json report.json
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

Each global is defined in the unit whose code owns it, the way the original
sources were split. `src/data.cpp` held most of them while placement had to be
pinned; with the honest-size rule (above) placement no longer scores, so they
move out by this rule, applied by script from the build objects' relocations:

1. Used by the code of exactly one unit: defined in that unit.
2. Used by several units of one module (`src/<module>/`): defined in the unit
   that references it most (ties: the lower layer, then the name); the others
   see the module header's declaration.
3. Used by several modules: a `float` or `double` constant goes to
   `src/float_constants.c` (see below); any other object goes to the lowest
   layer that uses it (nu2api, gamelib, gameframework, gameapi, legoapi,
   legogame, editor, then the top level), in its most-referencing unit.
4. Used only by other data (a string or a sub-table that only a table names):
   defined with that table. When the tables that name it go to different
   units, rule 2 or 3 picks among those units. A `static` string stays
   `static`; no static is shared by tables of two units.
5. Used by nothing: defined in the unit its retail address lies among (the
   original object order), or by the subsystem its name gives. A range with
   no name, type or reader at all (`dat_XXXXXXXX`) waits in
   `src/unreferenced_data.c` ([mapping status](../mapping/status.md#unreferenced-data-srcunreferenced_datac))
   until code that uses it is recovered, unless one unit's globals stand on both sides of it: then it is
   defined in that unit.

Two refinements keep the code identical and the files readable:

- A `float` or `double` constant whose owner is a C++ unit goes to
  `src/float_constants.c`: VC8 folds a `const` defined in the same C++ unit
  into an immediate or a `__real@` constant, while retail reads the named
  object from memory.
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

### What data.cpp still holds

Every other global is defined in its owning unit. `src/data.cpp` keeps six
definitions, each because its owning unit cannot define it yet without
changing code; each was moved and its proof failed:

| global | owner by the rule | why it stays |
|---|---|---|
| `PCDeviceBackend`, `PCDeviceStateCache` | nu2api/pc_device.cpp | C++ objects with constructor and destructor: their initialiser and atexit functions come out differently in that unit |
| `nu_keyboard_owner` | nu2api/pc_input.cpp | the same |
| `Text_LanguageList_Default` | legoapi/text.c | its initialiser copies string pointers at startup, which is C++; the owner is a C unit |
| `id_GRABCONTROL`, `id_GRABR2CONTROL` | legogame/game_obj.c | Tag_UpdateHint compiles differently with either one in its unit |

They belong to the tuning of the fragile functions ([symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md)).

`bad_fluff`, `bad_equiv` and `debris_box_corners` used to be here too: they
were declared `const`, so VC8 folded their values into the users. Retail
keeps them in `.data`, so they are not `const`; without it they sit in their
own units again. The same rule holds for any global: one that retail places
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
alignment padding. `python3 tools/datadiff.py` gives the current list. Known open:

- `MenuInfo` (`src/gameapi/gamemenuall.cpp`, class a): slots whose retail functions are not ported yet,
  so those menus have no enter, draw or update step (`--symbol MenuInfo --slots` lists them).
- The six globals still in `src/data.cpp` (above).
