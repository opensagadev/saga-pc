# Header plan: from saga.h to module headers

Until 2026-11-15 nearly every unit included one generated header, `src/saga.h` (33,569 lines). The owner's
decisions were: saga.h goes; declarations live in module headers that follow the Android decompilation's
tree; units stop declaring other units' functions and data themselves; enums and flags live in the header
of the struct that uses them; `decomp.h` takes only decompilation scaffolding; `externals.h` keeps only
what has no retail header. All of that is done. This page records the rules that came out of it and what is
still open; git history has the measurements of each step.

## Current state

- Every unit includes the module headers it uses, and nothing else. There is no compatibility header.
- Every module header compiles on its own, as C and as C++ (`tools/scan/standalone.py`, budget 0 in
  `config/standalone-budget.json`), and starts with `#pragma once`.
- `config/header-map.csv` lists the module headers that `tools/check.py` and `tools/scan/standalone.py`
  accept; its other columns record where each saga.h item went and why.
- `src/decomp.h` holds the diagnostic and logging macros only. `src/externals.h` holds the DirectX, D3DX
  and DirectSound declarations whose SDK headers the build does not extract.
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

## Step 1: split behind a shim (done)

saga.h was split into 421 module headers, grouped by header and reordered only where provably inert, with
saga.h reduced to a list of includes. Every unit still saw the same declarations; the objects were
compared unit by unit and the exact set by address before and after.

## Step 2: narrow units, on a common prelude

Narrowing a unit to the headers it uses needs those headers to compile on their own, in one part and
without an include cycle. What made that possible:

1. **The common prelude.** `nu2api/nucore/common.h` (the Android tree's prelude header) holds the platform
   headers, `externals.h`, the scaffolding macros (`STATIC_ASSERT`, `STUBBED`, `U64_PAIR`), the fixed-width
   types with their size checks and the engine's basic types (`f32`, `VARIPTR`, `MIN`/`MAX`). Every module
   header may include it first, so every unit opens the same files at the start.
2. **Includes from use.** Each header includes exactly the module headers whose names it uses by value.
3. **Pointers name the tag.** Where a header uses another one only through pointers to its structs, the
   pointer spells the tag and the header declares `struct T;` first, as the Android headers do. A redundant
   `struct T;` costs VC8 no symbol id; a `typedef` does.
4. `tools/fix/selfcontain.py` applies rules 2 and 3 to a fixpoint and, with `--move`, moves a type needed
   by value across a cycle next to its user.

Units were then narrowed in batches, the units of the fragile functions last and each alone
([fragile-flips.md](../compiler/fragile-flips.md) has their rows).

## Step 3: delete the shim (done)

saga.h, the transitional headers and the shim machinery are deleted, and each header's parts are merged
into one body. The tools that parsed saga.h parse a translation unit of every module header instead.
`tools/mapping/typexfer.py`, which edited saga.h in place, stops with a message until it learns the module
headers.

## Open

- The catch-all headers `src/globals.h`, `src/legoapi/legoapi_types.h` and
  `src/gamelib/util/gamelib_util_types.h` still need module owners for their items.
- Declarations no unit uses are deletion candidates; delete them header by header, each under the exact-set
  check, since each deletion changes the symbol-id count of every unit that sees it.
- `externals.h` could give way to the real SDK headers (`<d3d9.h>`, `<d3dx9.h>`, `<dsound.h>`, `<dinput.h>`,
  `<xinput.h>`) if setup also extracted the August 2007 SDK's `Include` directory.
- Class C and D declarations in units ([declarations.md](declarations.md)).

## Why header changes move unrelated functions

VC8 spends one symbol id on every declaration and on every distinct source file a unit opens (the same as
one typedef, in C and C++). Unused `#define`s, `#line`, guards, `#pragma once`, nesting depth and including
an already opened file cost nothing. A few fragile functions depend on the id count before them, modulo
about 64. So any header change that adds or removes a declaration or a file before them can move them;
that is expected, they are retuned honestly under the exact-set check, and padding declarations or files
to hold a count is steering ([Layout comments instead of STATIC_ASSERT](layout-comments.md#layout-comments-instead-of-static_assert)).
