# Returns, guards and loops

## The last `if (c) return 1; return 0;` (U18)

VC8 turns the final pair into arithmetic (`neg / sbb / add 1`) when the `return` after the `if` is
reached only by falling out of that one `if`, and keeps the branch when that `return` is shared with
another path in the source (tail merging of equal returns happens later and does not count):

```c
if (NuStrICmp(word, "pc") == 0) {          /* retail: test eax, eax / je <return 1> / xor eax, eax */
    NuFParGetWord(parser);
} else if (NuStrICmp(word, "wii") == 0) {
    return 1;
} else if (NuStrICmp(word, "xbox") == 0) {
    return 1;
}
return 0;                                  /* reached from the "pc" arm and from the last test */
```

`Text_IsOtherPlatformWord` is exact this way. A `&&` or `||` in the last `if` has the same effect.

## Return blocks

At first every `return K;` (and falling off the end) is its own block `mov eax, K / jmp exit`; identical
ones are merged late. Retail shows one of two shapes at the end of a function with several guards:
- **one epilogue that jumps enter in the middle** (`pop esi / pop ebx / mov eax, 1 / pop ebp / ret`):
  several `return K;` statements with the same value, merged into one block;
- **a separate `mov eax, K`, pops and `ret` for every failed guard**: *one* `return K;` behind an
  enclosing `if`, whose small block VC8 copies to every jump that reaches it, in guard order for
  `if (a && b && c)` and in reverse order for nested `if`s. A result variable with one `return r;`
  gives one block per assignment.

So more `ret` in retail than in ours means an enclosing `if` with one return where we have early
returns, and fewer means the reverse (sharpens I17 and I58; `Action_SetPath` exact at the first
compile).

- A variable initialised before a guard gives the guard a `ret` of its own:
  `i32 i = 0; if (p == NULL) return 0; for (; i < n; ++i)` gives `jne +1 / ret`, while
  `for (i = 0; ...)` jumps to the shared return (`TerrainFreeId`).
- Retail with two copies of one error block (`call Error / xor eax, eax / ret`) where ours has one: one
  guard reached by two paths. A search loop leaves `p = NULL` or breaks with `p = &pool[i]`, then one
  `if (p == NULL) { Error(); return NULL; }`; VC8 threads the known-NULL path to its own copy
  (`PCGraphicsCreateFramebuffer`). Two written-out guards are merged instead.
- A result initialised at its declaration keeps a register for the whole function and the exits merge
  (`mov eax, ecx`); retail with `xor eax, eax; ret` in several unmerged exit blocks is
  `if (...) { result = 1; ... } else { result = 0; } return result;` (`LineCrossedXZ`). A copied
  epilogue starting with a dead `mov eax, ...` means the branch only assigned the result and reached
  the one `return result;` through an `else if` (`CheckGizAIMessage`). Further result-variable shapes
  are I77.

## Which return block a jump lands on

Found by experiment, not read from the compiler.
- Separate statements `if (a) return k; if (b) return k;` keep the first return block right behind its
  test; later identical returns jump backward to it.
- One chain `if (a || b) return k;`, and a `return` in a `switch` case, put the return block out of line
  at the end, reached by forward jumps. The function's exit sits behind the block laid out last, or,
  if that block equals an earlier `return k`, behind the earliest one.
- Return blocks inside loops are moved behind the exit later and do not count.

So backward jumps to an early return block in retail mean separate guards (`ActionMusicFn`,
`NuStringTableGetById`, `FindNearestBreak`), and forward jumps to one block at the end mean one chain.
The rule is per function: `FindNextBreak` matches with the chain its sibling had to give up. When the
guard **after** a chain gets its own return block in retail and ours jumps into the shared one, the
earlier guards were separate statements (`AddMSituExtraTerrRot`). Two guards sharing one return block
that sits inline after the second test can be a small accessor called in the guard (I82).

## Where EBX, EBP, ESI and EDI are pushed (shrink wrap)

Read from c2.dll (`MscShrinkWrap`, run when the prologue is generated). Skipped for functions with a
`/GS` cookie or an aligned frame; those push everything at entry.

For each of the four registers the compiler builds a region: the blocks where the register is mentioned
on some path before and on some path after. The push goes to the region's entry; with several entries,
or an entry over a jump, it moves up to the common dominator, usually the function entry. Pops start at
the region's exits and are widened round by round until every pop site jumps straight to the exit
block. At this stage every `return` is its own block, so the push stays late only if every path out of
the region ends in a `return` of its own; code shared with a path that never touched the register (the
statement after an enclosing `if`, a common tail, one `return` that an early guard also reaches) pulls
the push to the entry.

| retail | our build | the original source |
|---|---|---|
| pushes at entry | pushes late, behind the guards | the guards do not return on their own: `if (ok) { body } return k;`, or shared closing statements behind the `if` |
| pushes late | pushes at entry | early guards with their own `return` |

`eduiMenuProcessInput` is the model case. A late push with a single `ret` whose failed tests jump into
the middle of the epilogue is fully nested source with no inner `return` (`Action_UseCurrentSpeed`; not
universal, `Action_MoveForward` gets worse). The push position often follows from another difference
(a value really used at entry, an inlined helper, a loop shape); check the first differing instruction
first.

## Loops and merged tails

- A guard and a bottom test is `for` or `while`; a bottom test only is `do while` or a first test the
  compiler can fold; only the first conjunct of `a && b` moves to the bottom. A top test with a
  backward `jmp` means the condition was not a plain leading test (`a || b`, `?:`, an inlined function
  with its own control flow, or a leading conjunct removed later as invariant).
- Both back edges jumping to the same loop top with no second loop header is one loop that returns from
  inside, not two nested `do while` loops (`NuQFntFindGlyphStart32` and its three siblings, which also
  made their callers exact).
- Stack cleanup not merged between two consecutive calls (`call A / add esp, 0xc / ... call B`, ours
  one combined `add esp`) means a block boundary between them: call A stood in both arms of an
  `if`/`else` and VC8 merged the identical tails (`SpeedBlur_Apply`).
- Two calls with the same argument registers are merged into one block placed at the site whose `if`
  body it is; they merge only when both sites use the same registers (`SuperCarry_SetTargetMom`).
