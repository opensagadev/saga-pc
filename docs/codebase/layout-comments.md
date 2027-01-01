# Layout comments

## The comment format

A struct states its layout in trailing comments instead of `STATIC_ASSERT`
lines. `tools/decomp-tools/decomp.py layoutcheck` computes the layouts with the MSVC x86 ABI
(libclang, C and C++, with and without `SAGA_DEBUG`) and fails on a wrong,
missing or misformatted comment in any struct that has a size comment.

```c
typedef struct EXAMPLE_PC { // size 0x14
    i32 id;                 // 0x00
    union {                 // size 0x4   every nested struct/union: size on its `{` line
        f32 timer;          //            direct members of a union: no offset
        struct {            // size 0x4
            i16 lo;         // 0x04       members of a struct in a union: absolute offsets
            i16 hi;         // 0x06  a note may follow the offset
        } halves;
    };                      // 0x04       anonymous: offset on the closing line
    u32 active : 1;         // 0x08:0     bitfields: storage unit and first bit
    u32 mode : 3;           // 0x08:1
    struct {                // size 0x2
        u8 x;               // 0x0c
    } grid[2];              // 0x0c       named: offset on the line of its identifier
    u32 tag;                // 0x10
} EXAMPLE_PC;
```

The size goes on the `{` line of the record and of every nested record (for an
array of inline records, the size of one element). A member's offset goes on
the line of its identifier, measured from the start of the outermost record;
members directly inside a union carry none. Offsets are lower-case hex,
zero-padded to the digits of `size - 1`. `layoutcheck.py --fix` rewrites the
older form, and `--convert FILE|STRUCT` writes the comments and deletes the
size and offset asserts that agree.

## Layout comments instead of STATIC_ASSERT

Struct layouts are stated in trailing comments, checked by `tools/decomp-tools/decomp.py layoutcheck` in the format above. The tree has no layout `STATIC_ASSERT` left (oddscan's
`assert-offsetof-header`, `assert-offsetof-unit` and `assert-sizeof` classes). `STATIC_ASSERT` itself is
defined in `nu2api/nucore/common.h`.

**Why asserts were not removed blindly.** VC8 numbers every symbol it creates in a translation unit from
one counter; the number shows in local label names (`$submit$136800`). A `STATIC_ASSERT` is a typedef and
costs ids (`offsetof` 3 in C and 4 in C++, `sizeof` 2), as does every other declaration and every distinct
source file a unit opens. A few fragile functions depend on that counter (with a period of about 64 ids),
not on which struct is asserted: removing one assert at the end of the old saga.h changed
`InitGameAfterConfig`, removing 12 to 18 changed `BlockadeRunnerDEjectCreature`. So `STATIC_ASSERT` names
its typedef with `__COUNTER__`, not `__LINE__`, which keeps line shifts from renaming symbols.

**The symbol-id-balancing asserts.** During the conversion the asserts of `AIPATHINFO`
(`gameapi/ai/aisys/aipath.h`) and `AISCRIPTPROCESSSTACK` (`aiscript_types.h`) were kept because together
they cost the 34 C ids that kept `DebrisSetup2`, `BlockadeRunnerDEjectCreature` and `BoulderSpawn` exact,
and `legogame/episodeIV` kept the asserts of two view types for `BlockadeRunnerDEjectCreature`. Those
asserts are no longer in the tree; the comments in the three files that point here mark where they stood. The rule stays: a function
that only matches because of a declaration count is a finding
([symbol-ids.md](https://github.com/opensagadev/decomp-tools/blob/main/notes/symbol-ids.md)), and the fix is a declaration of the right kind in the right place, not
padding asserts.
