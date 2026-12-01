# File-scope declarations in units

A unit should declare nothing at file scope that a header owns: the original declared shared functions and
data in headers. `tools/scan/declscan.py` parses every unit with libclang and the lint flags and puts each
file-scope prototype or `extern` without a definition into one class:

| Class | Meaning | Action |
|---|---|---|
| A | repeats an earlier declaration (a header the unit includes, or the same unit) with the same type | delete (`--fix`) |
| B | differs from the earlier declaration: unprototyped `()`, another array bound, an attribute | keep, review by hand |
| C | forward declaration of a function or variable defined later in the unit | keep until the unit is in retail order |
| D | defined in another unit (or a vendored library) and declared by no header | move to the owner's header |
| E | defined in no source (retail-only or dead); `E+` used, `E-` unused | delete `E-` |

```sh
python3 tools/scan/declscan.py                       # per-unit counts, records in build/declscan.json
python3 tools/scan/declscan.py src/legoapi --list --classes BD
python3 tools/scan/declscan.py src/legoapi --fix --dry-run
python3 tools/scan/declscan.py --check               # class counts against config/declscan-budget.json
python3 tools/scan/declscan.py --write-budget        # lower the budget after removing declarations
```

`make check-core` runs `--check`, so a unit that adds a declaration fails; declare it in the owner's header
instead ([headers.md](headers.md) says which header owns what). `--fix` deletes only whole-line
declarations without a comment of their own: a comment above, a trailing comment or a nearby
`MATCH-EXCEPTION` keeps a declaration.

## Rules

- Do not add a declaration a header the unit includes already has. Run
  `python3 tools/scan/declscan.py <unit> --list` before committing.
- A declaration that has to stay for matching (unprototyped `()`, a different local type, declaration
  noise) gets a comment that says why; the comment makes `--fix` keep it.
- Deleting a redundant declaration is not always codegen-neutral: it changes the symbol-id count of the
  unit ([Layout comments instead of STATIC_ASSERT](layout-comments.md#layout-comments-instead-of-static_assert)). Prove every removal with `make proof`, bisect a
  change to the declaration that causes it, and keep that declaration with a comment. The first pass found
  two such cases: `ShaderLexicalClassesInit` in `shader_dictionary.cpp` (it moved
  `ShaderCompilerDictionary::EmitAttribute`) and five declarations in `nu3d_includes.cpp` (they moved
  `NuDeferredFilterGen::render`).
- Build the Debug kind too (`make -k BUILD_KIND=Debug build`): a declaration used only in a diagnostic macro
  or a `#ifdef SAGA_DEBUG` block is invisible to the Matching build. `declscan.py` counts those uses.

## Classes C and D wait for the layout move

Classes C and D depend on which unit holds which function, so they are left alone until the move to the
retail compilands ([units.md](units.md)) is finished. The budgets in
`config/declscan-budget.json` have their current counts (2026-11-30: A 20, B 1, C 462, D 32, E 5).

1. Re-run the scan after each move: moving functions into their original units turns class D declarations
   into C or into nothing.
2. Class D: put the remaining cross-unit declarations into the header of the owning subsystem. Measure every
   move across all units, since a change in what a unit sees can move the fragile functions.
3. Class C: with a unit in retail address order most forward declarations can go. Keep those where a user
   comes before the definition in retail too, because the original needed them as well.
4. Classes B and E: review by hand. `DXGetErrorString9A`/`DXGetErrorDescription9A` come from DxErr9.lib and
   `__movsd` is an intrinsic.
