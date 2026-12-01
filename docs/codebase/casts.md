# Cast audit: which casts are needed, and which hide a wrong type

A decompilation collects casts: each one made a function compile or match when it was written, and few
were removed when the types got better. `tools/scan/castscan.py` puts every explicit cast in `src/` into a
class by the reason it is there, and `config/castscan-budget.json` holds the count per class, which only
goes down (`make check-core`).

```sh
python3 tools/scan/castscan.py --stats                       # counts per class
python3 tools/scan/castscan.py --report                      # largest root causes; build/castscan/
python3 tools/scan/castscan.py --list redundant-identity,redundant-implicit src/legogame/bolt.cpp
python3 tools/scan/castscan.py --check                       # class counts against the budget
python3 tools/scan/castscan.py --write-budget                # lower the budget after a cleanup
python3 tools/scan/castscan.py --fix redundant-identity,redundant-implicit src   # then make format
```

The scan parses each unit with libclang and the lint flags (32-bit MSVC target, the unit's language), and a
second time with `-DSAGA_DEBUG` when the unit uses a diagnostic macro, so casts only Debug compiles are
counted too. It records C-style casts, functional casts, `static_cast`, `reinterpret_cast` and
`const_cast`. A cast in a `src/` macro body counts once, at the `#define`; casts that `NULL` and SDK macros
expand to are skipped, and `lib/` is not scanned. The scan cache (`tools/unitcache.py`) re-parses only the
units whose inputs changed.

## Classes

Each cast gets the first class whose rule applies, in this order. The budget column is
`config/castscan-budget.json` of 2026-11-30 (17,970 casts in all).

| Class | Cause | Rule | Budget |
|---|---|---|---:|
| redundant-identity | redundant | source and target are the same type after typedefs | 5 |
| redundant-implicit | redundant | the implicit conversion of an assignment, initialization, return, prototyped argument or integer promotion gives the same value without a diagnostic | 3 |
| codegen-steering | steers code | a redundant cast listed in `config/castscan-keep.csv`: VC8 compiles the unit differently without it | 52 |
| discard | idiomatic | `(void)` of an unused value or parameter | 30 |
| null-pointer | idiomatic | `(T *)0` | 2 |
| address-constant | int-pointer | other integer constant cast to a pointer (fixed address, GUID table entry) | 52 |
| raw-offset | missing field | `(T *)((u8 *)p + 0x..)`, `(T *)((u32)p + n)`: a field or a struct is missing | 353 |
| embedded-base | idiomatic | the record is the first field of the other one (C inheritance); an upcast can become `&p->base`, a downcast stays | 887 |
| view-type | duplicate type | a `*_VIEW` overlay type on either side | 52 |
| duplicate-type | duplicate type | a record defined in a unit, or under one name in several files, on either side | 49 |
| declaration-type | wrong declaration | the same declaration is cast to the same type at half or more of its uses: its declared type is wrong | 848 |
| layout-compatible | duplicate type | records with identical fields, or one a prefix of the other | 48 |
| function-pointer | wrong prototype | a prototype or a table element type does not fit | 514 |
| field-address | missing field | address of a field cast to another type (`(NUVEC *)&mtx->m30`): a row or sub-struct the field list lacks | 106 |
| byte-pointer | laundering | pointer cast from or to `void *`, `char *`, `u8 *` that is not one of the above | 228 |
| record-pun | wrong declaration | pointer to one record cast to an unrelated record | 358 |
| scalar-pun | steers code | `f32 *` <-> `u32 *` and similar bit access | 293 |
| int-pointer | int-pointer | pointer to integer or integer variable to pointer (`(u32)p + n`, handles) | 639 |
| const | const | qualifier-only cast, mostly `(char *)` of a `const char[]` passed to a parameter that lacks `const` | 981 |
| void-pointer-cpp | necessary | `void *` to an object pointer in C++ (allocations, callbacks) | 1,300 |
| unprototyped-argument | necessary | argument of a call without prototype | 0 |
| vararg | necessary | argument in the variadic part of a call | 26 |
| enum, bool | idiomatic | integer <-> enum or bool | 4 / 6 |
| float-int | steers code | floating <-> integer | 3,022 |
| float-width | steers code | `double` <-> `float` | 3,878 |
| truncation | steers code | integer to a narrower integer | 2,182 |
| signedness | steers code | integer to another signedness | 1,810 |
| widening | steers code | value-preserving widening that changes the arithmetic type | 189 |
| class-hierarchy | idiomatic | C++ base/derived conversion | 42 |
| other | other | record construction, references | 7 |

The same check also budgets `size-literal`: literals that equal the size or element count of the object
they act on and should be written with `sizeof` (`tools/fix/sizeofnames.py`).

Notes on the rules:

- *redundant* is decided from the types alone and is conservative: no pointer cast from an integer literal,
  no cast in an lvalue, `sizeof`, an unprototyped or overloaded call, an enum target in C++, and an
  arithmetic context only when the promoted source type is already `int`.
- *declaration-type* groups the casts of one declaration by target type and mode. A CRT or SDK declaration
  is never a candidate, and neither is a const cast.
- The steering classes are counted, not judged: some of their casts are needed for the exact build and some
  are not. A new one still raises the budget, which shows it in review.
- `--report` groups casts by root cause across classes: one declaration change can remove a
  `byte-pointer` cast in C and a `void-pointer-cpp` cast in C++ at once.

## Kept casts

A cast the rules call redundant stays when the exact build needs it. Each one is a row of
`config/castscan-keep.csv` (file, function, cast text, occurrence, reason) and is counted as
`codegen-steering`, so the redundant classes stay near zero. They were found by removing each cast alone and
re-scoring the unit (`tools/matching/unitscore.py`); a cast stays when its removal changes any score of the
unit. Typical reasons: a `(f32)` of a float expression that changes the x87 code (`terrain_query.cpp`), a
`(bool)` without which `NOSContext::operator==` is not exact, and identity casts in `nu3d_includes.cpp` whose
removal moves `NuDeferredFilterGen::render` through the unit's symbol count.

Narrowing casts also steer code: `id = (i16)object->id` loads a `u16` field with `movsx` instead of `movzx`,
and `(u16)qrand()` passed to a function emits an explicit `movzwl` before the push. Neutral narrowing casts
are not a cleanup target either: they state an intended narrowing.

Removing a cast in front of a field access can uncover a literal that `tools/scan/oddscan.py` then counts as
a magic number. The raises this caused are reviewed lines in `config/budget-raises.txt`, paid back by naming
the constants ([magic-values.md](magic-values.md)).

## Open

The redundant casts are gone, and the `void *` globals and fields that every use cast to one type are typed.
What is left needs more than a cast deletion:

- **Unit-local declarations** (`declaration-type` with the declaration in a unit): retype, delete the casts,
  prove the objects.
- **Record pairs**: `NUVEC4` embedding `NUVEC`, `numtx_s` with row vectors, the vector and matrix wrapper
  puns (`VuVec`/`VuMtx` against `NUVEC`/`NUMTX`), `APIOBJECT` as the first member of `GAMEOBJECT`, the
  terrain shape-batch stream and the `AISCRIPTPROCESS` puns. One pair per change, with a full build.
- **`const`**: make the parameters of the helpers that receive name tables `const char *`.
- **Function pointers**: type the tables; callbacks that really take different arguments keep their cast.
- **Pointers with several record types**: `gizmo_s.object`, `gameobject_s.grapple`,
  `nudisplaylist_pc_s.items`, `NuDebrisVertexData`; a union or a cast per type.
- **Signedness of declarations** (`id_*` globals, `EdFileReadChar`): the load extension follows the declared
  type, so these are matching experiments, each with a full exact-set comparison.
