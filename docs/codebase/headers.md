# Module headers

Declarations live in module headers that follow the Android decompilation's tree. Units do not declare
other units' functions and data themselves ([declarations.md](declarations.md)).

## Current state

- Every unit includes the module headers it uses, and nothing else. There is no compatibility header.
- Every module header compiles on its own, as C and as C++ (`tools/decomp.py standalone`), and starts with
  `#pragma once`.
- `config/headers.txt` lists the module headers, one path per line relative to `src/`. `tools/check.py`
  accepts no other project header, and `tools/decomp.py standalone` compiles each of them alone. Add a new
  header to it.
- `nu2api/nucore/common.h`, the Android tree's prelude header, holds the platform headers, `externals.h`,
  the scaffolding macros, the fixed-width types and the engine's basic types (`f32`, `VARIPTR`,
  `MIN`/`MAX`). A module header may include it first.
- Each header includes exactly the module headers whose names it uses by value. Where it uses another
  header only through pointers to its structs, the pointer spells the tag and the header declares
  `struct T;` first, as the Android headers do. A redundant `struct T;` costs VC8 no symbol id; a
  `typedef` does.
- `src/decomp.h` holds the diagnostic and logging macros only. `src/externals.h` holds the DirectX, D3DX
  and DirectSound declarations whose SDK headers the build does not extract.
- Enums and flags live in the header of the struct that uses them.
- The Ogg/Vorbis sources get their API from the library headers that `config/ogg-vorbis.patch` restores
  ([DEPENDENCIES.md](../../DEPENDENCIES.md)).

## Where a declaration goes

A declaration goes to the module header the Android tree has for it (by name). Otherwise, by the first
rule that applies:

1. A variable or function defined in a unit goes to the header of the defining compiland (several
   definitions: the lowest address).
2. Otherwise to the compiland whose units mention it most (ties: the lowest address).
3. A type that only headers use goes where most of its users went; a struct reached only through a forward
   typedef goes with the typedef.
4. A global only data mentions goes to the header of its nearest placed neighbour in retail data; a type
   that one header's items use goes to that header.

A declaration that only one unit needs stays in that unit, or in a header the other units do not include:
moving a single-user type or prototype into a widely included header changed unrelated functions
(`FixUpLevels`, `BlockadeRunnerDEjectCreature`).

## Open

- The catch-all headers `src/globals.h`, `src/legoapi/legoapi_types.h` and
  `src/gamelib/util/gamelib_util_types.h` still need module owners for their items.
- Declarations no unit uses are deletion candidates. Delete them header by header, each under the
  exact-set check.

A header change that adds or removes a declaration or an opened file can move a few unrelated functions;
[symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md) explains why.
