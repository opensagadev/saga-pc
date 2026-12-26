# Reference symbols from sibling builds

This material is available to the maintainers only; the tools marked *reference* in [tools.md](../tools.md)
do not run fully without it. Two private references help with names, source shape and file assignment.
Neither is ever committed; both
stay untracked under `build/reference/` (git-ignored), and every tool that reads them prints a notice and
exits 0 without them. The engine changed between the games, so a hint is a lead: retail bytes decide.

## PS2 symbol dump

A symbol dump (stdump format) of a PS2 build of another game by the same studio, on an older version of the
engine, gives for about 10,900 functions the original source file, the prototype with parameter names and
types, and every local variable in declaration order; a second file has the struct, union, enum and typedef
definitions with offsets. About 2,560 function names also exist here.

```sh
python3 tools/mapping/refsyms.py NuAllocFPar          # reference prototype and locals next to ours, with hints
python3 tools/mapping/refsyms.py --overlap            # functions in both, non-exact first
python3 tools/mapping/refsyms.py --hints out.json     # hints for every non-exact function in both
python3 tools/mapping/refsyms.py --structs [NAME]     # same-named structs: field type differences that change code
python3 tools/mapping/refsyms.py --files              # reference source file next to our unit
```

What paid off:

- **The reference has no local for this.** A decompiled port caches `&array[index]` or `object->field` in a
  local, which VC8 keeps in a callee-saved register, while the original indexed the array at every use
  (`NuAllocFPar`, `NuFileBeginBlkRead`, `NuStringTableUnload`, `NuMemFileRead`). Not universal: where retail
  reads a global once (I4 in [the idiom catalogue](https://github.com/opensagadev/decomp-tools/blob/main/notes/idioms.md)) the change makes it worse, so keep it only when
  it helps.
- **Repeated locals show inlining.** A local declared twice is a helper of the same unit expanded inline
  (`NuStrNICmpW` declares `c` twice, the parameter of `NuToUpperW`), so the original called that function
  rather than using a macro.
- **Bitfield names** for words we treat as masks (`APIOBJECT.flags_low`). A header struct change moves code
  in unrelated units, so it needs a full build and match before it is kept.

Parameter type differences are mostly PS2-specific (`i64` file positions, `u8` colour channels).

## Sibling build disassembly

A later game on the same engine, compiled by GCC for i386 with its symbol table and the source file of every
function (default `build/reference/batman-mac`), shows the original source structure independently of VC8:
which calls are made and in what order, constants, float versus double arithmetic, field offsets and store
order.

```sh
python3 tools/mapping/sibling.py NuPortalWhichRoom            # summaries and three listings
python3 tools/mapping/sibling.py NuPortalWhichRoom --summary  # summaries only
python3 tools/mapping/sibscan.py                              # detectors over every non-exact function
python3 tools/mapping/sibscan.py --detector calls             # one detector
python3 tools/mapping/sibscan.py --exact-sample 600           # false-positive rate per detector
python3 tools/mapping/sibscan.py --all --names out.csv        # original-name candidates
```

`sibscan.py` runs detectors (`joins`, `vararg`, `stores`, `calls`, `consts`, `files`, `shape`) that report
where the sibling and retail agree against ours, so a hit cannot fire on an exact function. What it found:

- a second `if` instead of `else if` (I46), `va_start` instead of a walked parameter pointer (I47), a store
  the source made conditional, an error block at the end of the function;
- a function compiled in the same unit as an empty hook it calls (I35);
- where the sibling has one call reached from two branches, retail usually tail-merged two identical calls:
  make the two paths identical rather than writing one call;
- a `u16` step or angle where retail keeps an `int` shows as a zero extension in ours.

It does not help with register choice, x87 order or store scheduling, which GCC does differently, and many
sibling functions were rewritten after the PC release; GCC also inlines helpers retail calls, so a call-list
difference alone is mostly noise.

`--all --names` proposes original names for placeholder names whose aligned sibling name is unique.
`config/sibling-names.csv` keeps the open suggestions (`high` when the pair appears in two functions or the
names share a word, `low` otherwise; check `low` rows by hand), and `tools/decomp.py rename` applies a reviewed
list.
