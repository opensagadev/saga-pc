# Symbol ids and fragile functions

Read from c2.dll and proven on `BoulderSpawn`. The allocator also makes candidates for constants,
among them the **address** of every global or function used more than once. They sit in a table of
64 buckets (`ImmedHashTable`, `GrgImmedTupleHash`): an integer constant in bucket `value & 63`, an
address in bucket `symbol id & 63`. Candidates are numbered in bucket order, and the numbers break
every full tie. The symbol id is one counter per translation unit: a global, function, string
literal, float constant or static local gets the next id when the unit first uses or defines it.
Prototypes, unused declarations and macros create no symbol. A new `typedef struct` in a shared header
is not neutral: one added four-byte struct typedef in `numtl.h`, used nowhere, flipped
`BlockadeRunnerDEjectCreature`, while added comment lines did not.

So everything the unit uses before a function shifts later ids, and a function flips when two of its
address constants change order modulo 64 (`BoulderSpawn` is exact for 0 to 5 extra referenced externs
at the top, differs for 6 to 49, is exact again from 50, with period 64). A header edit flips a
function when it changes what is used or compiled: an inline function, a data definition, a literal;
one added declaration or struct view in a shared header moved unrelated functions measurably.

A scan of every uniform shift 1 to 63 over nearly all units made no differing function exact. Only four
exact functions react: `BoulderSpawn`, `BlockadeRunnerDEjectCreature`, `FixUpLevels` and
`BoltTypes_Configure`; header moves showed `DebrisSetup2` reacts too. If one of them flips after an unrelated
change, it is this effect. Do not edit the function, and do not add or move a declaration only to flip it back
([source rules](../source-rules.md)): accept the flip of a correct change as described below, and do not tune
headers to fix other functions. The compiler is deterministic: identical source and headers give
identical code.

## The fragile list

[config/fragile-functions.txt](../../config/fragile-functions.txt) lists these functions by linker symbol.
`make proof` prints a lost one as `fragile lost:` and fails. A fragile flip caused by a correct header or type
change is accepted with `--allow-fragile` (`make proof ALLOW_FRAGILE=1`) and named in the pull request
description. The fragile functions get one tuning pass when the headers are final; do not drop a correct type
change to keep them exact. Add a function to the list only when it was exact and reacts to the symbol count.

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
