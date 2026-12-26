# Symbol ids and fragile functions

Read from c2.dll and proven on `BoulderSpawn`. The allocator also makes candidates for constants,
among them the **address** of every global or function used more than once. They sit in a table of
64 buckets (`ImmedHashTable`, `GrgImmedTupleHash`): an integer constant in bucket `value & 63`, an
address in bucket `symbol id & 63`. Candidates are numbered in bucket order, and the numbers break
every full tie. The symbol id is one counter per translation unit: a global, function, string
literal, float constant or static local gets the next id when the unit first uses or defines it.
Prototypes and macros create no symbol. An unused `extern` of a variable does take a number: when the
declarations that nothing defined or used left the shared headers, `SubItemMenu`, `NuRndrParticleGroup` and
`FixUpLevels` became exact again. `BoulderSpawn` followed when the globals that only their own unit
uses (`AreaMusic`, `ExtraModelList` and four more) left `areas.h` too. A new `typedef struct` in a shared header
is not neutral: one added four-byte struct typedef in `numtl.h`, used nowhere, flipped
`BlockadeRunnerDEjectCreature`, while added comment lines did not.

So everything the unit uses before a function shifts later ids, and a function flips when two of its
address constants change order modulo 64 (`BoulderSpawn` is exact for 0 to 5 extra referenced externs
at the top, differs for 6 to 49, is exact again from 50, with period 64). A header edit flips a
function when it changes what is used or compiled: an inline function, a data definition, a literal;
one added declaration or struct view in a shared header moved unrelated functions measurably.

A scan of every uniform shift 1 to 63 over nearly all units made no differing function exact. Only four
exact functions react: `BoulderSpawn`, `BlockadeRunnerDEjectCreature`, `FixUpLevels` and
`BoltTypes_Configure`; header moves showed `DebrisSetup2` and `SubItemMenu` react too. If one of them flips after an unrelated
change, it is this effect. Do not edit the function, and do not add or move a declaration only to flip it back
([source rules](../source-rules.md)): accept the flip of a correct change as described below, and do not tune
headers to fix other functions. The compiler is deterministic: identical source and headers give
identical code.

`SubItemMenu` loads `0.0f` and `1.0f` after `SelectSubItem()` in the original's order only for a run of about ten
numbers in 64, and one unused `extern` less in `levels.h` was enough to leave it. No local order inside the
function changes it. The original has 144 bytes between the globals of `shop.cpp` that no code reads: they stand in the
unit as marked filler, split into as many variables as the function needs. When other data of the unit moves in or out, the number of
pieces changes with it.

## The fragile list

[config/fragile-functions.txt](../../config/fragile-functions.txt) lists these functions by linker symbol.
`make proof` prints a lost one as `fragile lost:` and fails. A fragile flip caused by a correct header or type
change is accepted with `--allow-fragile` (`make proof ALLOW_FRAGILE=1`) and named in the pull request
description. The fragile functions get one tuning pass when the headers are final; do not drop a correct type
change to keep them exact. Add a function to the list only when it was exact and reacts to the symbol count.

## Where a variable's candidate number comes from

Symptom: several values are reloaded at a loop head or loop end in another order, or two equal stack slots
are swapped, and nothing else differs. The order follows the candidate numbers, and those are not counted
up from the variables. Read from c2.dll (`Globregs`) and traced:

1. Every constant and address gets a number, 1, 2, 3, ..., at its first use in the code.
2. The constants with a single use are dropped again, walking the 64 buckets upwards (an integer `value & 63`,
   an address `symbol id & 63`, the newest first inside a bucket). Their numbers go on a stack.
3. The variables take their numbers from that stack, the last dropped one first, and count on from the end
   when it is empty. They come in the order of their symbol records: the parameters from the last one, then
   the locals in the order of their first reference (an initialised declaration counts, an uninitialised one
   does not). A variable with several separate lifetimes takes one number for each; a local that is
   substituted into its use takes none.
4. Each retry pass numbers the split pieces in ascending order of the old numbers, from the stack of the
   numbers the pass before gave back.

So a symbol id only matters through the bucket of an address with a single use, and inside the function the
position of a variable in step 3 decides. An initialised declaration moves it: the order in which `LoadAreaCharacters`
initialises `icon_stage`, `skip_text_scroll` and `load_type` decides its slots (a header change can turn the
needed order round, so try the others when only its slots are swapped); `DrawSubItems` needs `ypush` and `items`
initialised at the top (as its sibling `SubItemMenu` has them), which gives `item_scale` a lower number than
`normal_push`. A pointer local that only holds the address of a static array
(`list = DrawList;`) is substituted away but still shifts the numbers: `Hub_DrawFreePlaySelect` reloaded `0.0f` last
in its icon loop until the array became a `static` array inside the function, indexed directly.

`NuRndrParticleGroup` has only parameters in the affected positions: it needs the id of
`NuDebrisVertexData` in bucket 49 to 62, which nothing inside the function decides. What was missing were
globals of the unit in front of it: data that no recovered code reads, but that lies between this unit's
globals in the original, had been kept in `src/unreferenced_data.c`. Defined in the unit, it makes the
function exact. Dummy globals behind the includes (scratch only) show in one compile whether a function
depends on the unit's numbers at all; `Signals_Load` does not.

A function that needs a few hundred more numbers of its own can have lost a calculation: one whose only user
is compiled out on PC. The optimiser removes it, but its locals and inlined helpers have taken their numbers.
A vector helper with three arguments takes 18. `DrawSelectedSock` computes the frame's axes and corners for a
drawing that is not in the PC code: 16 `ChrisVuVec` calls give the 288 numbers that were missing. The marks are
constants of the unit that no code reads (`DogfightSockHalfWidth`) and a loop that ends without using its results.

## Measuring what a header edit costs

The counter can be read. Compile a file that includes the header and returns a large structure by value,

```c
#include "nu2api/nu3d/numtl.h"
struct big { int a[64]; };
struct big idprobe(struct big *p) { return *p; }
```

with `/FAs`, once as C and once as C++: the hidden result temporary is named `$T<n>` in the listing, and
`n` is the counter at that point. Costs measured this way: a bit-field member, named or unnamed, 1 id
in C and in C++; any other member 1 id as well (`u8 a[3]` is one member, `u8 a, b, c` three); an
anonymous `struct` 1 id in C and 7 in C++ on top of its members; a changed tag name or a reordered
member 0.

`FLOWBOX.state_flags` (gizflow.h) became one `u16` bitfield of eleven named bits (enabled to
output_state) in place of a byte view and a two-member bitfield: C++ `n` stayed equal and the fragile
functions stayed exact, C rose by 6 with no loss. The `int` view of the colour picker flags in edui.h (a
`u32` word and four bitfields in place of a `u8` word, four bitfields and `u8 unknown_6d[3]`) is one
member less: `n` falls by 1 in both languages and `BoulderSpawn` flips, so it was not kept.

A layout change in a shared header keeps the fragile functions when `n` is the same before and after in
both languages. `NUMTLATTRIB` became an 8-byte structure (one anonymous union more): merging its two
bitfield views into one structure and naming the fields the code already used by mask (`alpha_ref`,
`skip_mask`) brought `n` back to the old value, and `BoulderSpawn` and `BlockadeRunnerDEjectCreature`
stayed exact. One id less flipped `BoulderSpawn`; one anonymous structure more (eight ids in C++) flipped
`BlockadeRunnerDEjectCreature`.
