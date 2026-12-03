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
`BoltTypes_Configure` (docs/compiler/fragile-flips.md). If one of them flips after an unrelated change, it is
this effect: restore it by moving a declaration or reference, not by editing the function, and do not
tune headers to fix other functions.
