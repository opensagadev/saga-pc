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

More shapes that keep the branch (measured on micro-tests, one property varied at a time):

- **Two mask tests that VC8 merges.** `(x & A) == 0 && (x & B) == 0` (or `(x & A) || (x & B)`) on one value
  becomes a single `test x, A|B` when both masks need the same operand width; a byte mask and a dword
  mask stay two tests (`test eax, 0x40000` / `test al, 0x88`). The merge happens after the `if`/`return`
  pair was looked at, so the branch stays. Retail with one combined `test` and a kept branch where a
  single-mask source gives `neg / sbb` had two overlapping tests: `CanWearHatsInFreePlay` tests
  `TELEPORT` and `JEDI | BLASTER | TELEPORT` (retail `test eax, 0x40088 / je <return 0>`).
- **`switch` with the `default` return first.** `default: return 1; case A: if (f()) return 1; break;
  case B: if (f()) return 1; break;` followed by one `return 0;` keeps a `test / jcc` per case and does
  not merge the two calls; with `default:` written last the two cases are merged into one block, and
  with `return f() != 0;` or a case-local `return 0;` the pair becomes `neg / sbb` (`Grapple_GetOutput`).
- **A flag assigned from a comparison and tested next.** `hit = f() != NULL; ... if (!hit)` gives
  `neg / sbb / neg / jne`; `if (f() != NULL) { hit = 1; }` gives retail's `test eax, eax / jne`
  (`Bolt_Init`).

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

The one return behind a loop also decides the constant at the loop's latch. Retail ends the loop with
`mov eax, 1 / sub [count], eax / jne top`, returns 1 without loading it again, and sends the failed guards
and the loop's entry test to a separate `mov eax, 1 / jmp` that enters the same epilogue. That is one
`return 1;` with **every** guard, the first one included, nested around the loop: the copy behind the latch
then shares a constant piece with the `sub`. With only the first or only the second guard nested the latch
stays `sub [count], 1` (`Action_CreateSplineCreatures`, exact).

A `bool` function that returns `xor eax, eax` / `mov eax, 1` (and its callers test `al`) returns the
value of an `&&`, `||` or comparison, which VC8 types `int`; `return true;` / `return false;` give
`xor al, al` / `mov al, 1`. A search loop with `if (...) { if (x == K) break; return true; }` was a
found flag and one `return found && x != K;` (`MenuCanChangeMultisample`, exact; changing the
return type to `i32` instead matches the function but loses its two callers, which test `al`). An `int` 0/1 stored into a byte (`positive[face] = dot >= 0.0f ? 1 : 0;`) gives the same
`eax` forms (`PostShadowComputePlanes`, exact).

The copies of a `return result;` read the variable. Where the result was never assigned on that path
they return the register its initial constant sits in (`mov eax, ebx`), which is how to tell a result
variable from early `return K;` statements ([How a constant gets a register](registers.md#how-a-constant-gets-a-register-read-from-c2dll-traced)).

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
- **A constant result held in a callee-saved register.** Retail sets a register at entry (`mov ebx, 1`),
  returns it at the shared exit (`mov eax, ebx`) and has one separate exit with `xor eax, eax`, while the
  same constant as a call argument stays an immediate (`push 1`): the register is the result variable, not
  a constant candidate of [Constants in registers (U8)](registers.md#constants-in-registers-u8). The variable keeps its register only when one `return result;` at the end is
  reached by every path and one arm assigns it: `i32 result = 1; if (a) { if (b) { ...; if (open) { ... }
  else { result = 0; } } } return result;`. With early `return result;` guards, or `return 0;` in the arm,
  VC8 propagates the constant and emits `mov eax, 1` (`aieditor_Save`, exact with the nested form).
  A `return i;` from inside a search loop is such an early return too: retail with `or ebx, -1` at entry,
  `mov eax, ebx` at the guard exits and the zero-trip exit, and `or eax, -1` only behind the finished loop
  was `i32 result = -1; if (tid != 0) { if (...) { ... } else { for (...) { ...; result = (i32)i; break; } } }
  return result;` (`NuGScnRestoreTID`, exact; with `return (i32)i;` in the loop the guards still return
  an immediate).
  An `else { ...; return result; }` arm in the middle of a chain counts as well. When retail jumps from that
  arm straight into the code of a later `else if` with the same statements (tail merged), the arm only cleared
  a flag: `i32 moving = 1; if (a) {...} else if (b) {...} else { moving = 0; } if (moving) { ... result =
  f(); ... } else if (jumping == 0) { idle; }` with one `return result;` (`TightRope_MoveUpdate`, exact;
  `if (a || b) { if (a) ... }` keeps the register but tests the float twice).

### The copy limit: eight predecessors (round 84)

The copy of the final return is made only while the return block has **at most eight predecessors**.
Measured on nested `if`s in front of one `return r;` (and of one `return 1;`), read from the blocks at
register allocation: six inner tests plus the outer test plus the fall-through are eight paths and
every one gets its own `mov eax, r / jmp exit`; one more test and the block stays single, reached by
nine jumps. Every jump to the block counts, also the fall-through of an `else` arm; an `else` arm
reached by three tests of an `&&` chain is one path.

What follows from a block that was not copied:

- The result is **one variable for the whole function**: every assignment and the single read at the
  end. With four other values across calls it gets no register and lives in memory:
  `mov [slot], 0` at the entry, `mov [slot], 1 / mov eax, [slot]` in an arm (the store and the load
  are not folded, because the small block is copied only after the registers are assigned, and only in
  place of an unconditional jump), and conditional jumps from every guard to one shared
  `mov eax, [slot]`. With copies, each assignment has a return of its own and becomes a constant
  (`mov eax, 1`, `or eax, -1`), and the part that still holds the initial value is a separate piece
  that may get a register in the blocks where one is free.
- An early `return r;` inside the function is never copied (it is not the block in front of the
  exit); several of them are merged late.

**Source rule.** Retail keeps the result in a stack slot (or in one register) and reads it at one
shared exit where ours returns constants per path: count the paths into the final return. Eight or
fewer in ours means the original had more arms: a `&&` guard written as nested `if`s with an `else`
of its own each (`NetworkObjectManager::Acquire`: `if (id != 0) { object = Find(id); if (object !=
NULL) {...} else { result = -1; } } else { result = -1; }`, nine paths, exact), or early `return 0;`
guards that were nested `if`s around one `return result;` (`ThermalDetonator_MoveCode`: every
`return 0;` gone, `result = 1;` after `KillPart`, exact). The reverse also holds: more than eight
paths in ours and per-path constants in retail means fewer arms in the original (a joined `&&`).
Scanner: `/tmp/claude-0/wt1-scripts/r84/retscan.py` (what sets `EAX` in front of each `ret`, both
sides), `stld.py` (retail `mov [slot], K / mov eax, [slot]`).

## Block layout: which block follows which

Read from c2.dll and checked on micro-tests (2026-12-05). Three steps decide the order of the blocks of a
function; nothing in them looks at what a block does (no "cold" calls, no `NULL` or error heuristics, no
loop-depth or frequency estimate: `BpComputeFlowgraphProbabilities` is never called in a build without
profile data, `FgWeightFlowGraph` only by the inliner and the x87 stack mapping, and
`FgSimpleBranchPredict` only swaps a `jcc`/`jmp` pair by block number).

1. **One reordering, early** (`FgDFOReorderLoopRecog` in `dop2_InitialOptsAndSetup`, after inlining and
   before every optimisation): `GrInitDFOWalk` walks the flow graph depth first and
   `FgChangeNextToDFOEx` relinks the blocks in reverse post-order. At a conditional branch the walk
   takes the **branch target first and the fall-through last**, so the fall-through block is placed
   right behind the test and the branch target behind everything that only the fall-through reaches.
   The front end writes `if (c) A; else B;` as "jump to `B` unless `c`", so:

   | source | order of the blocks |
   |---|---|
   | `if (c) A; else B; J` | test, `A`, `B`, `J` |
   | `if (a && b) A; else B; J` | tests, `A`, `B`, `J` |
   | `if (a \|\| b) A; else B; J`, `if (!(a && b)) A; else B; J` | tests, **`B`, `A`**, `J` (the first test jumps *to* `A`) |
   | `if (a \|\| b) { A; return; } rest` | tests, all of `rest`, then `A` in front of the exit |
   | `if (c) { A; return; } rest` | test, `A`, `rest` |

   Loops aside, a block reached from several places lies behind all of them.
2. **Later passes keep that order.** Jump threading, tail merging and return merging only redirect
   jumps and delete blocks. A test on a flag that every path sets to a known value disappears, and its
   arms stay where the `if` statement stood. Two equal blocks that both run on into the same join (the
   arms of `if (a) { K } else if (b) { K } else { rest }`) are merged into the **later** one; two equal
   blocks that end in `return` are merged late into the **first** one, and the second test jumps
   backward ([Which return block a jump lands on](#which-return-block-a-jump-lands-on)).
3. **`FgCodeMotion`** (in `dop2_FinalFlowOpts`, after the last tail merge) makes two passes over the
   finished code.
   - *Pull up.* For every unconditional `jmp L` to a label further down, where the code in front of `L`
     does not fall into `L`: the run from `L` to the next instruction without fall-through (`jmp`,
     `ret`) is moved up behind the `jmp`, and the `jmp` is deleted. Everything that stood between the
     `jmp` and `L` now lies behind that run. This is how a block gets **behind the function's `ret`**
     with a `jmp` back into the function: it stood between a jump and that jump's target.
   - *Copy.* A `jmp` to a short run that ends without fall-through is replaced by a copy of the run
     (the limit in the code is 20 bytes when optimising for speed, 2 otherwise; read, not measured).
     This makes the separate `pop ... ret` of each return.

### Reading retail

| retail | the source |
|---|---|
| first test jumps forward to the body, second test jumps over it (`jne body / ... / jne after / body:`), body runs on into shared code | one `\|\|` condition; with an `else` arm the `else` block lies first |
| same shape, but the body ends in `ret` and stands right behind the second test | **not** `\|\|` with `return` (that body lies at the end) and not two separate `if (..) { K; return; }` (those keep the first copy and jump backward): `if (a) { K } else if (b) { K } else { rest of the function }`; also in the middle of an `else if` chain whose arms run on to the end: `SpawnFlightFighter` is `if (id == 85) { K } else if (id == 84) { K } else if (id == 86) { K } else if ...`, written like the chain above it, not `if (id == 85 \|\| id == 84 \|\| id == 86)` |
| a block behind the last `ret` that ends in `jmp` back to a call or a join | the `then` arm of an `if`/`else` that other code jumps past: usually a test on a state variable set to constants above (`if (stuck == ATTACHED) { A } else { B }` where the paths that set `stuck = SUNK` go straight to `B`). The block stood *in front of* the code its `jmp` returns to |
| the exit code (cookie check, pops, `ret`) in the middle of the function behind an early `return k`, and the last statements end in `jmp` back to it | the shared `return k` block was laid out last, behind the final `return other;`, and was reached by a taken branch before the walk came to the end of the function (open: `AddGameMsg`) |
| the shape of the second row with three tests, the return block behind the third, in a function whose registers are pushed after an earlier guard (shrink wrapping) | here separate guards `if (a) return 0; if (b) return 0; if (c) return 0;` give it too (`PcRegisterDynamicGeometry`; the `else if` chain compiles the same, `\|\|` puts the block at the end) |
| an arm of one `if` laid out between the parts of another arm: test of a mode flag, a toggle with threaded copies, the other mode's body, the rest | a separate `if (!mode && key) { toggle }` in front of the `if (mode) ... else ...` chain, not the toggle nested in the `else` arm (`edanimDoInput`: the sound toggle beside the particle toggle) |
| the failure block (error call, `return NULL` tail) in the middle of the function, right behind the first unconditional `jmp` of the main body, reached by one forward `je` | the pointer was set in both arms and tested again, failure arm first: `if (arena != NULL) { header = ...; } else { header = NULL; } if (header == NULL) { fail; } else { body; return header; }`. The second test is threaded away; the pull-up then moves the start of the body in front of the failure block (`NuDatOpenEx`) |
| an arm that sets a pointer to an address jumps past the `test eax, eax` of a NULL fallback behind the `if` chain, where ours jumps to the test (one byte of a short jump, which a listing with jump targets left out does not show) | the fallback belongs to the other arm only: `if (a) { p = &x; } else { p = NULL; if (b) { p = f(); } if (p == NULL) { p = &y; } }`. With `p = NULL;` in front of the whole chain and the test behind it VC8 does not thread the address arm (`MoveGameCamera`, exact) |
| the function's exit (pops, `ret`) stands in the middle, right behind a search loop's last test and the store of its counter, and the last arm of the function has a copied epilogue of its own | the loop leaves by a closing test inside the body, not by the loop condition: `i = 0; while (1) { if (match) { work; break; } i++; if (i >= n) { break; } }`. The way out is then a conditional jump to the exit; the counter's store gets a block of its own in front of the exit and is pulled up behind the loop together with it (`Stage5_Alt_Update`; with `for (i = 0; i < n; i++)` the last arm falls into the exit) |
| an early test jumps to the closing clamp instead of to the `ret`, and every ending `case` of a script loop runs into the same clamp | the loop stands in an `if` and runs on a flag: `if (wait <= 0) { done = 0; do { switch (...) { ... done = 1; break; } } while (done == 0); } if (wait < 0) wait = 0;`, no `return` in the cases (`NuTexAnimEnvProc`) |
| the `else` arm lies far below and its last store is a `jmp` back into the last store of the `if` arm's inner `if` | that inner `if` stood once behind the whole `if`/`else`; the `else` arm had already cleared its flag, so VC8 threads the second test away (`UpdateSaveSlots`) |
| a search loop whose bottom test ends in `jmp` straight to the "not found" block, while the found path runs the work and then tests the index again (`cmp edi, -1` / ... / `jne`) | the work stood **inside the loop in front of the `break`**: `for (; i != -1; --i) { if (match) { work; break; } } if (i == -1) { clear }`. With the work behind the loop both exits run into it and VC8 threads nothing (`DogfightResetSpace`) |
| the return block right behind the last of several guard tests, `jne` over it to the rest, in a function that pushes registers after the first guard | separate `if (x) return 0;` statements, not one `\|\|` guard (the `\|\|` puts the block at the end); `MovePlayer_TWIST`, `MovePlayer_GUNSHIPIN`, `MovePlayer_CIRCLE` (same as `PcRegisterDynamicGeometry` above) |
| a short block (one or two loads) behind a `ret`, ending in `jmp` **back into the middle of the sibling arm**; the registers are pushed at the function entry and the value loaded in both arms is used second (`movzx esi, [other]` before `movzx ecx, [loaded]`) | no join in the source: the statements after the load were **written out in both arms** of the `if`/`else`, inside one enclosing `if` with a single `return` behind it ([Statements written in both arms](#statements-written-in-both-arms)) (`Condition_GotOpponentLOS`) |
| `mov eax, K` in front of the last test (`cmp ..., 0 / mov eax, 1 / je`), neither arm sets `eax` again, and the constant register is used as an operand in an arm (`and ebp, eax`) | both arms of that `if` end the function with a `return K;` of their own: `if (c) { A; return 1; } B; return 1;` (`Action_SetInvulnerable`; with one `return 1;` behind the `if`/`else` each exit gets its copy of `mov eax, 1` between the pops) |

`PartImpact_ThermalDetonator` (exact) shows the second and third row. The two `KillPart` guards are an
`if` / `else if` without `return`, the rest of the function is the last `else`; and the sounds are not
played where `stuck` is set but in one place:

```c
if (stuck != THERMALDET_BOUNCED) {
    if (stuck == THERMALDET_ATTACHED) {
        PlaySfx("imp_thermalDet_attach", &part->position);   /* retail: behind the ret, jmp back to the call */
    } else {
        PlaySfx("FS_WaterJump", &part->position);
    }
    stop = part->stop_fn;
    ...
}
```

The single attach block also explains why retail computes `&part->position` again in it although one of
the two paths that reach it has the address in a register.

Open cases, with what the layout says: `Action_MoveForward` (the `player == NULL` return lies in front of
the guard's return: it was reached by the walk after the guard's return block, so it is not the last
statement of the function), `instNuGCutSceneSwapBuffers` (the third test stands behind the body and jumps
backward with the member loaded into a register: two bodies at layout time, merged later),
`AddGameMsg` (row four).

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

## Which of two equal tails a jump lands on

Measured on micro-tests (2026-12-05), one property varied at a time. Three arms `A`, `B`, `C` end in the
same statement (`*out = value;` followed by the join), and arm `A` is nothing but that statement because
its value is already in a register or on the x87 stack (`*start_frame = 0.0f;` with the zero kept from an
earlier compare). VC8 merges `A` with exactly one neighbour and the third arm keeps its own copy of the
store:

| source order of the arms | the jumps for `A` land on the store of |
|---|---|
| `A`, `B`, `C` | `B` |
| `A`, `C`, `B` | `C` |
| `B`, `A`, `C` | `B` |
| `C`, `A`, `B` | `C` |
| `B`, `C`, `A` | `C` |
| `C`, `B`, `A` | `B` |

So **the arm that is only the shared tail joins the arm written just before it, and the next one only when
it is written first.** The layout of `B` and `C` follows their own test, so the two facts together give
the source order. `PCCutCharacterAni3`: retail lays out `values[10]` before `character->start_frame` and
the `0.0f` case jumps to the second store, so the zero arm was the last one:
`if (*index != 0 && *index != 255) { if (count > 10) {...} else {...} } else { *start_frame = 0.0f; }`
(with `if (*index == 0 || *index == 255) { *start_frame = 0.0f; } else if ...` the jump lands on the first).

The same holds for `return k;`. An early `return 1;` that retail sends **forward into a return block in
the middle of the function** (a block that two arms reach behind a `fstp st(0)`), while the last statements
of the function have a `mov eax, 1 / ret` of their own, is not shared with the final `return 1;`. The
arms did not return: the closing statements were written out in each arm that needs them and one
`return 1;` follows the whole `if`/`else if`/`else` (VC8 merges the repeated statements into one block and
puts the shared return behind the arms that skip them). `Indy_MidSpecialMove_GrappleClimb`:

```c
if (difference > tolerance) {
    direction = 1;
    if (hover <= 0.0f) { destination = position; stop = 0; SetSpecialMove(...); }
} else if (difference < -tolerance) {
    direction = 2;
    if (flags & AT_MAX_LENGTH) { destination = position; stop = 0; SetSpecialMove(...); }
} else {
    destination = position; stop = 0; SetSpecialMove(...);
}
return 1;
```

With `if (!(hover <= 0.0f)) return 1;` in the arms and the closing statements once at the end, every
instruction is the same and only the early `return 1;` jumps to the last block. Open: `TakeOver_SetAction`
(a constant arm that retail merges with the fallback assignment of the next arm, ours with the arm after).

## A store that both arms make is pulled in front of the branch after register allocation

`FgTryHeadMerge` runs in the late flow passes and moves a statement that both arms of a branch have in common in front of the
test, also from the middle of an arm when nothing before it depends on it. Until then each arm has its own copy, so what the store
needs stays alive in the arm. The symptom: one pointer in an arm takes `ECX` although `EAX` is free, and a store of the zero in
`EAX` stands in front of the test. `StartBlock` (exact) has `block_attacker = ...; blocked_part = NULL; blocked_attack_stage = ...;`
in both arms. With `blocked_part = NULL;` written before the test, or as the first statement of both arms, the store is
moved before the registers are chosen and the pointer takes `EAX`.

## The order of the pop and reload blocks in front of a join

Read from c2.dll and traced on `UpdateAnimPacket`. The symptom is a set of small blocks in front of a join (`mov ebx, [slot]`, `fstp st(0)`) in another
order, or an arm whose `fstp st(0)` stands at its start instead of its end.

- `Color` and the x87 stack mapper put one extra block on each edge that needs a reload or a pop. They stand in front of the
  join in the order of the join's list of predecessors.
- `FgTryTailMerge` then takes every `jmp` to the join in code order and merges what it has in common with the block that falls
  into the join. It looks at dependences, not at positions, so a pop at the start of an arm moves to its end when it can be shared.
  When the last block of the row holds the reload, an earlier arm that ends in the same reload takes it first, and the pops can
  no longer be merged.
- Jumps that were threaded through a later test stand in the list in code order of the blocks they come from. So the order
  changes when a value is **assigned in an `else` of its own per test** in place of one initial value: with
  `if (mode && a != b) { if (p != NULL) { ...; transition = 1; } else { transition = 0; } } else { transition = 0; }` the inner
  edge comes before the outer ones, with `i32 transition = 0;` or one `&&` chain it comes last. The assignments leave no
  instruction.

## Statements written in both arms

Traced in c2.dll on `Condition_GotOpponentLOS` and checked on two micro-tests (2026-12-05). Layout by
reverse post-order cannot put a block behind the code it jumps to: every block lies behind all blocks
that reach it. So an arm that stands behind the `ret` and jumps **back** into its sibling did not have
that edge when the blocks were laid out. The two arms each had the whole code, and the copies were made
one only at the very end.

- Equal statements in both arms of an `if`/`else` stay two copies through the optimiser, the code
  generator and register allocation (the tuple list at `dop2_GlobalRegAlloc` and at
  `dop2_PostCodegenFlowOpts` still shows both). They are merged by `FgDoCommonTailMerge`, called from
  `FgDoLateFlowOpts` in `dop2_FinalFlowOpts`, just before `FgCodeMotion`. A variable assigned in both
  arms and tested once behind them is a real join instead, and the second arm falls into it.
- `FgDoCommonTailMerge` takes two jumps to the same label and keeps the code of one of them; the other
  block keeps only its differing head and gets a `jmp` into the kept copy. Which arm is kept follows from
  the order of the label's list of jumps, as listed here for two common cases (how the order comes about:
  [Which copy of a shared tail is kept](#which-copy-of-a-shared-tail-is-kept)):

  | the arms run on to | kept copy | shape |
  |---|---|---|
  | the function's own exit: one `return` behind an enclosing `if`, registers pushed at entry | the **first** arm's | second arm = its head behind the `ret`, `jmp` back |
  | a pop block made by shrink wrapping: an early guard with a `return` of its own in front, registers pushed late | the **second** arm's | first arm = its head, `jmp` forward over the second head; the same bytes as an assignment in both arms and one test |

- Arms that are equal as a whole leave nothing of the test in the code, but both copies and the test
  are there during register allocation: each copy's references count for the priorities of its variables,
  and the tested variable gets one more reference. `PC_INPUT_RUNTIME::AssignBinding`: the two stores of the
  simple-device exit written in both arms of `if (active == 2)` raise the last web of `value` from -25 to
  -19, level with the command cursor and the `value` web of the full-axis loop, which gives retail's
  registers there (cursor in memory, `action` reloaded into ECX); `active` then also gets `bank`'s home
  in front of the `this + action * 6` temporary. A test with `else if` in place of `else` does not do it.
- Because the copies exist until after register allocation, the operand order can differ from the
  one-test form: here `packet->owner->object_id` is loaded before `opponent->object_id` in each copy
  and after it when the test is written once (measured, not explained).

```c
if (packet != NULL && packet->owner != NULL && packet->owner->objptr != NULL) {
    object = packet->owner->objptr;
    if (object->player.character_context == CHARACTER_CONTEXT_FORCE_PUSH) {
        opponent = object->player.force_target;
        if (opponent != NULL && (line_of_sight[...] & ((u64)1 << opponent->object_id)) != 0) {
            return 1.0f;
        }
    } else {
        opponent = (GAMEOBJECT *)packet->opponent;
        if (opponent != NULL && (line_of_sight[...] & ((u64)1 << opponent->object_id)) != 0) {
            return 1.0f;
        }
    }
}
return 0.0f;
```

With `if (packet == NULL || ...) return 0.0f;` in front and the same two arms, the second copy is kept
and the code equals the one-test form except for the place of `push esi`; with the one-test form no
guard shape reaches retail. So read the three signs together (block behind the `ret` with a backward
`jmp`, entry pushes, operand order) before writing a statement twice.

### Which copy of a shared tail is kept

Symptom: every register agrees and only the place of one shared tail differs (retail keeps the first arm's
copy and the second arm jumps back, ours the reverse). Read from c2.dll and traced on
`PC_INPUT_RUNTIME::ExportConfig` (open: the button and key arms).

- The jumps to the label are compared in list order, each with every later one. Both tails of `ExportConfig`
  stayed with the **earlier** jump of the list, in both orders of the list. (The code also has a path that keeps
  the later one, for a tail that cannot be cut off cleanly; not seen in a trace.)
- The jumps of the two arms start in source order. When the register allocator
  splits a variable or a constant into pieces and a piece must be loaded on the way into the label, a
  conditional jump to that label gets a small block of its own for the load. If the load goes away again the
  block is merged into the label, and that merge **reverses the whole list**. One such block turns the kept
  copies round, two put them back.
- So the source of the tail itself is the wrong place to look: two spellings of the arms that compile alike
  leave the order alone. In `ExportConfig` reading `kind` before `button` turns it round (two blocks instead
  of one), but also exchanges the registers of `this` and `port`. What decides is which constants and
  variables are split over the tests in front of the label.

Whether two equal tails are merged at all, read from the same pass and traced on `CharacterTestPathCnx`. Symptom: retail
keeps several `mov eax, 1 / pop / ret` blocks, or two arms with the same bytes, that ours merges.

- With optimisation for speed a common tail must be longer than 20 bytes, counted from the jump upwards through labels. A tail that
  is a whole block, entered only by jumps, needs no length. After one merge the kept jump has credit, and further short tails (a lone
  `mov eax, 1`) join it.
- When no code falls into the label (the exit, for example), one pair of jumps is merged without a length test: the first jump of
  the list that shares its last instruction with a later one. The list runs from the end of the function to its start. The merged
  instruction then stands in front of the label, and every other jump with the same last instruction joins it.
- So a block that falls into the exit keeps every `return 1` apart. The form of the **first** guard decides that: written as two
  ifs, each with its own `return 0;`, `CharacterTestPathCnx` is exact with a plain `if (...) { ... } return 0;` at the end; as one
  `if (a || b) return 0;` the pair is two `return 1`, and an early `return 0;` as the last guard repairs only a part of it. An arm
  that ends in its own `return 1;` shares 5 bytes more with the other arms than one that runs on to a common `return 1;`, which
  can carry the tail over the limit.

The same pass explains a **hoisted return value**. When both arms of the last `if` end in a `return K;`
of their own, each arm holds a `mov eax, K` when the late flow optimisation runs; the two are merged
into one in front of the branch (`cmp ..., 0 / mov eax, 1 / je`), and the peephole pass then uses the
register for an equal constant in the arm (`and ebp, eax`). With a single `return K;` behind the
`if`/`else` there is one return block at that time; `FgCodeMotion` copies it into each arm afterwards
and the `mov eax, K` stays between the pops. `Action_SetInvulnerable`:
`if (enabled) { ...; return 1; } object->invulnerable = 0; return 1;` inside the `else if`, in front of
the function's last `return 1;`.

Since the copies are register-allocated apart, a scratch register alone can show them. One call behind
an `else if` chain (`... } else { return; } Spawn(...);`) where only the register of a loaded argument
differs (`movsx eax` against ours `movsx edx`) was written in each arm that reaches it
(`GameBlowUpBlownUpFn_LSW`). Two calls in an `if`/`else` storing into a result local that is tested
once behind them, where retail loads the pointer argument into the register of a dead variable
(`mov edi, [edi + 0x20]`) and ours takes a fresh one, were `if (Call(...) == 0) { clear; }` in each arm
with the member read directly (`instNuGCutSceneClipTest`).
The same holds for a whole register swap: a list append `if (prev != NULL) prev->next = s; else head = s;
prev = s;` where retail keeps `head` in `EBP` and reloads a parameter from the stack (ours: the
parameter in `EBP`, `head` spilled) had `prev = s;` in each arm (`CutScriptLoad`). The copies give
`prev` and `s` more references, which moves the parameter below `head`.
A list insert at one of two heads, where retail holds zero in a register (`xor ecx, ecx`) for the
`pending` test, the `set->prev` store and both `list != NULL` compares (`cmp eax, ecx`) and ours uses
immediates and `test`, had `set->prev = NULL;` in each arm instead of once above the `if`
(`CutTriggerSetCreate`): the two copies are one store again after the merge, but their references
make the zero a register candidate.

A guard that also tests a parameter the loop uses, `if (... || first_time == 0 || count == 0) return 1;`
in front of a `for (i = 0; i < count; ...)`, where retail keeps a constant (`mov ebp, 0x200`) in the
register ours gives `count`: the sibling form `if (packet == NULL || packet->owner == NULL) return 1;
if (first_time != 0) { if (count != 0) { for ... } } return 1;` (`Action_SetCircleDirection`). One
`||` guard, all four tests nested, or `first_time`/`count` in one guard give `count` the register or a
second return block. The same sibling form `if (first_time != 0) { ... } return 1;` in place of
`if (first_time == 0) return 1;` gave a local cleared before the guard (`object = NULL;`, zero held in
its register from the entry) the higher priority over a pointer parameter (`Action_SetLastSafePathPos`).

`UpdateGameMenu` (not exact yet, 84.7% to 93.1%) gave two more readings of the layout table. Retail
with the `then` block right behind the tests of an `||` and the `else if` block behind it (ours: `else`
block first) was not one condition: the first tests set the flag the last one reads,
`if (Menu_InSaveFlow != 0 || Menu_InLoadFlow != 0) { menu_active = 1; } if (menu_active != 0) {...}
else if (...)`, like the two `menu_active` statements above it. And two neighbouring `else if` arms with
the same one-statement body, where retail jumps from the first arm's last test forward into the second
arm's body and ours keeps two copies of the body, were one `else if ((a && b && c) || (d && e))`.

The opposite case: an expression that both arms of an `if`/`else` compute, which VC8 computes once
in front of the branch (ours) while retail computes it in each arm, with an f32 store and reload
(`fstp dword [esp+N]` / `fld dword [esp+N]`) in one arm right behind it. Writing the value once, as a
local, as an `(f32)` cast or with the other constant spelling (`0.5`, `0.5f`, `/ 2.0`) is computed once
just the same. Retail had **compound assignments to the member**: `z *= 0.5f; z += fraction * maximum;`
in one arm and `z *= 0.5f; z -= fraction * maximum;` in the other. The first store is dead and goes
away, but its rounding to f32 stays as the store and reload through a temporary, and nothing is shared
between the arms (`MovePlayer_GUNSHIPIN`, exact; its twin `MovePlayer_CIRCLE` computes the same thing
with a `half_speed` local in one arm and is still open).

Still open, with the same kind of difference (which of several equal exits the conditional jumps land
on): `PC_DEVICE_BACKEND::SetSurfaceRenderTarget` (retail keeps the viewport statements in the first arm and
puts `SetRenderTarget(index, NULL)` behind the exit), `ReadPad`, `NuAllocDumpRecords` (retail tests the
record again behind the bad-pointer report although it is known).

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

### Where the saves and restores go (read from c2.dll, traced)

`MscShrinkWrap` works on the block list in layout order, after the instructions have their registers.
`MscSWGatherLiveness` marks the blocks that mention each register; two passes (`MscSWReachOut`,
`MscSWReachIn`) turn that into the region: a block is in the region of a register when a mention reaches
it from above and another one can be reached from it. `MscSWSaveRestoreLoc` then looks at every block of
the region whose predecessors are not all inside:

| the predecessors of the region block | where the `push` goes |
|---|---|
| none is in the region | the start of this block |
| some are; an outside one has this block as its only successor | the start of **that predecessor** |
| some are; the outside one falls through into this block and also branches elsewhere | the end of the predecessor, on the fall-through |
| some are; the outside one **jumps** here | no place: `MscExpandSaveLoc` takes the nearest block that dominates every save place, and the region grows to it |

Restores mirror this (`MscExpandRestoreLoc`; taken from the traced places, the routine was not read line
by line): a `pop` stands in a block whose predecessors are all in
the region, or on a fall-through edge; a restore that would be needed on a **jump** into a block that
paths without the register also reach makes the region grow over that block, which then asks for a
save on its other predecessors, and so on until nothing changes. More than one save place always
becomes one at the common dominator. So a late push survives only where every way out of the region
is a block of its own or a fall-through.

What this means for the return blocks (micro-tests, the dump of the save and restore places per
register is the tracer hook of this round):

- **One `return K;` behind the enclosing `if`**: every jump that reaches it has its own copy of
  `mov eax, K / jmp exit` at this stage ([Return blocks](#return-blocks)), so each path pops what it
  pushed in its own copy. The registers are pushed late and the function ends in several
  `mov eax, K / pop / ret` runs (or, with early `return K;` guards, in one epilogue that the guards
  enter behind the pops).
- **The inner arm ends in its own `return K;` and the same `return K;` follows the enclosing `if`**:
  the trailing return is one block, shared by the failed guards (which never touched the register) and
  by a failed test behind the register's first load. The pop cannot stand on that jump, the region
  grows to the function entry, and retail shows `push reg` right behind the first compare, every guard
  jumping to one `mov eax, K / pop reg / ret`:

  ```c
  if (first_time != 0) {
      if (packet != NULL && packet->owner != NULL && packet->owner->objptr != NULL) {
          object = packet->owner->objptr;
      }
      if (object != NULL) {
          for (...) { ... }
          return 1;
      }
  }
  return 1;
  ```

  `Action_SetCanTakeOver` is exact this way. The early-guard form (`if (first_time == 0) return 1;`)
  pushes `EDI` behind the guards, and the fully nested form with one `return 1;` gives three return
  runs. The sign is a register pushed at entry that the early exits do not need, with the pop **behind**
  `mov eax, K` in the one exit.
- **A register used only inside a loop** is pushed at the start of the loop's landing pad, the empty
  block that `LgMakeLandingPad` puts in front of every loop header (second row of the table: the pad's
  only successor is the header). The pad stays a block of its own behind the block that holds the
  initialisations and parameter loads, so the push comes last in front of the loop:
  `push esi / push edi / mov edi, [mask] / ... / push ebp`. Retail with that push in one run with the
  others (`push ebp / push esi / push edi`, `PCBuildModelLayerList`) had the initialisations in the same
  block as the pad. `while`, `for`, `do` with `break`, the initialisations at the declarations or in the
  `for` header all keep the two blocks apart; open.
- **A parameter loaded at entry in retail and behind the zero-trip test in ours** (`push ebx / mov ebx,
  [buf]` in front of the first call, `AIScriptCopyConditions`, `AIScriptCopyActions`,
  `antinodeEditor_GetNearestAntinode`: a list loop behind one call, the parameter used only in the
  loop). The load is placed by the register allocator before `MscShrinkWrap` runs, and the push
  follows it. The function is `static`: its parameters have a reference at the entry
  ([where a parameter is loaded](registers.md#where-a-parameter-is-loaded-round-75)). All three are
  exact with it.

## Loop rotation: when the test is copied to the bottom

Read from c2.dll and checked on micro-tests (2026-12-05). Rotation is one step of loop recognition
(`LgBuildLoopGraph`, called from `FgDFOReorderLoopRecog` right after the block reordering and before every
optimisation): `LgZtripTest1` copies the loop's **header block** (everything from the loop top up to and
including the first conditional branch) in front of the loop and moves the original to the bottom. There is
no size limit and no cost estimate, and calls in the test do not matter. (`FgTryLoopInversion` is a second
mechanism that only runs when optimising for size.) The copy is made only when all of these hold at that
moment, i.e. for the code as the front end wrote it:

1. the loop is reducible and has no `__try` region (`LgFindLoops` flag);
2. the last block of the loop ends in an unconditional jump to the header (so not `do ... while`);
3. `LgHasZtripTest`: the header ends in a conditional branch whose **taken** target lies outside the loop,
   in the directly enclosing loop (or in no loop for an outermost loop);
4. `LgUsefulZtripTest`: the body is not empty;
5. `LgDontDupLoopTest`: the header holds none of two special instructions (not reached by ordinary code;
   intrinsics and calls in the test are copied like anything else).

Condition 3 is the one that source shapes fail. The front end writes `while (c)` as "jump out unless `c`",
`if (c) break;` as a jump out, and a `continue` in a `while` as a jump straight to the header (it does not
make a second loop). So:

| source | result |
|---|---|
| `while (a)`, `for (;a;)`, `while (a && b)`, `for (;;) { if (!a) break; ... }`, `while (1) { if (a) {...} else break; }` | rotated: guard in front, test of `a` at the bottom; a `continue` jumps to the bottom test |
| `for (;;) { x = f(); if (x == 0) break; use(x); }`, `while ((x = f()) != 0)` | rotated, and the statements in front of the first test are copied with it (one copy in front of the loop, one at the bottom) |
| `while (a \|\| b)`, `while (!(a && b))` | not rotated: the first branch jumps *into* the body |
| the test is an inlined function with a branch of its own: `if (x >= n) return false; ...; return true;`, `if (c) return 1; return 0;`, `return a && b;` | not rotated: the first branch goes to the helper's `return`, which is still inside the loop; `return a < b;` is rotated |
| `done = 0; while (!done && a)`, `while (p == NULL && tries > 0)` with every path of the body setting the flag to a known value | rotated on the flag, then both copies of the flag test are folded away: what is left looks unrotated (see the flag rule below) |
| `?:` or a comparison of a logical value as the condition | the header is copied, but it is not the whole test; the result has a top test and a backward `jmp` |
| the last statement is `if (c) continue; break;` | a conditional jump from the bottom back to the top test |
| two real back edges to one top: `top: while (a) { ... goto top; }` | two nested loops with one header; the inner test leaves both loops at once, so nothing is rotated |
| `while (a) ;` | the header's own branch is turned round and jumps to itself |

### Two back edges

A rotated loop has one bottom test. Two backward `jmp top` come from an **unrotated** loop:

- the last block of the body is short (`store; jmp top`, up to 20 bytes) and `FgCodeMotion` copied it into
  each arm that jumped to it (`LoadSourceLines`: `line.length = 0;` once in the source, twice in retail);
- in a loop that was never rotated (`\|\|`, a helper returning `a && b`) the arms of an `if`/`else` at the
  end of the body are not merged at all, so each keeps its own copy of the closing statements; in a flag
  loop (rotated first, then folded) they are merged as usual.

### Reading retail

| retail | the source |
|---|---|
| top test, backward `jmp`, and the test is the first lines of a small helper that has an out-of-line copy nobody calls | `while (Helper(...))` with the helper inlined: `ShaderCompilerParser::LoadSourceLines` is `while (ReadLine(input, &offset, &line)) { ... }` (61 differing instructions down to 1) |
| top test of a counter, the pointer cleared at the loop top (`xor esi, esi` / `test ebx, ebx` / `jle`), the counter decremented as the first thing in the body, a failed attempt jumping to the clear and a `NULL` result jumping behind it | `while (p == NULL && tries > 0) { --tries; p = f(); if (p != NULL && rejected) { p = NULL; } }`: the pointer is the flag. A `for (tries = 50; tries > 0; --tries) { ...; break; }` is rotated (`SpawnMeleeCreatureType`) |
| bottom test of a pointer that the top test has just shown to be non-`NULL` (`mov ecx, esi` / `test ecx, ecx` / `mov esi, [esi]` / `jne top`), with the load of the next element between the test and the jump and once in front of the loop | both pointers are advanced at the end of the body and the condition tests both: `next = knot->next; while (knot != NULL && next != NULL) { ...; knot = next; next = next->next; }`. With `for (...; knot != NULL; knot = next) { next = knot->next; if (next == NULL) break; ... }` VC8 removes the bottom test and the loop looks unrotated (`SplineObject::Draw`, exact) |
| `lea edi, [ecx + eax]` / `mov eax, edi` and the following compare uses `eax`, where ours compares the first register and copies afterwards | the pointer that walks was the variable and the kept start value was a repeated expression: `c = text->data + *position; ...; Append(text->data + *position, count);`, not a `start` local copied into `c` (`ReadLine`, exact) |
| a loop on two tests whose first copies share one loaded index, while the bottom copies read it from memory again, and a copy of the compared float (`fld st(0)`) made between the two top tests | the loop tests only the second condition: `if (i < n) { while (t[i] <= x) { ...; if (i >= n) { break; } } }`, not `while (i < n && t[i] <= x)`. The copy is hoisted in front of the header, which is the second test alone (`StateAnimEvaluate`, exact) |
| `cmp; jmp` at the bottom into the `je exit` of the top test | not a rotation difference: both copies of the test exist and the function's return block lies elsewhere (block layout, `AIPathNodeDistanceToPathNode`) |

## Loops and merged tails

- **A loop that keeps its test at the top (`test / jcc exit` ... `jmp top`, no copy of the test at the
  bottom) is most often a flag loop** (the other sources are in the table above). VC8 copies only the
  first conjunct of a loop condition to the bottom (rotation). With `done = 0; while (!done && a && b) { if (...) { done = 1; } else if ... }` that first
  conjunct is the flag: its entry copy folds (the flag is 0), its bottom copy is threaded per path (the
  arm that sets the flag jumps to the exit, every other arm jumps straight back to the top), and the
  flag itself disappears. What is left is the unrotated test of `a && b` with a backward `jmp` from
  every arm. A plain `while (a && b)` with `break`, `for (;;)` with a leading `if (!a) break;`, and a
  `for` in an `if` are all rotated (the test of `a` appears twice). `(a && b) != 0`, `a ? b : 0` and a
  loop-invariant first conjunct give the same unrotated code, but the flag is the spelling the
  programmers used: `SpecialMoves_Configure` and `Pulses_Configure` (`done`, parser loops; the latter
  needed no `goto` any more), `Customiser_NextPieceLeft`/`Right` and `GizForce_UpdateHint`
  (`found = 0; while (!found && i < n) { if (...) { found = 1; } else { ++i; } }`). Signs in retail:
  the counter is incremented only on the not-found path, the loop test is kept even where the first
  trip is known (`mov edx, K / cmp edx, K+8 / jge`), and a guard before the loop reaches a `return` of
  its own. `if (found) { return 1; }` behind the loop gives the two separate return blocks.
- In `Customiser_NextPieceLeft` the single-caller static helper `Customiser_ResourceAvailable` is
  inlined when the call stands in a `while` body and stays a call in a `for` body with the same
  statements (seen there; not a general rule yet). An out-of-line retail copy of a helper that no
  retail code calls can therefore still be a helper call in the source.
- An `else if (keyword && NuFParGetWord(parser))` whose failed second test goes on to the next keyword
  comparison (retail jumps to the next `else if`, ours to the loop top) had both tests in one
  condition, not a nested `if` (`Pulses_Configure`).
- A long guard whose failing tests all jump straight to the "not found" code behind a search, with no flag set for
  it, is one negated condition around the search: `if (!(a || b)) { joined = 0; for (...) { ... } if (!joined) {
  continue; } }`. A local that holds the result of the guard gives other blocks and another split of the constants
  (`PlayersDropInOut`, exact).
- A guard and a bottom test is `for` or `while`; a bottom test only is `do while` or a first test the
  compiler can fold; only the first conjunct of `a && b` moves to the bottom. A top test with a
  backward `jmp` means the condition was not a plain leading test (`a || b`, `?:`, an inlined function
  with its own control flow, or a leading conjunct removed later as invariant).
- **A label padded to 16 bytes (`lea esp, [esp]`, `lea ecx, [ecx]`) that no backward jump reaches** marks a loop
  the optimiser removed late. A loop under `if (swap && size > 1)` with `size` a local constant 1 leaves such a pad
  in `ObjectCall`; an empty loop, `do { } while (0)`, `for (;;) { ...; break; }` and a one-trip loop leave none.
  The guard has to be a local that is not `const`: `i32 flag = 0; if (flag != 0) { for (...) { } }` leaves the
  pad in `MakeFreePlayModelList`, while a literal, a `const` local and an empty table are folded before the
  loop gets its label. What the dead block holds still shifts the numbers of later functions of the unit.
  Whether a loop label is padded also depends on its address (`AlignmentWins`, read from c2.dll). With more than 8
  bytes used in the 16-byte line it always is. With fewer, only when less than three whole instructions of the loop
  still fit in the line. So a missing pad, or one more, can be the consequence of another order of the first
  instructions: `Hub_DrawFreePlaySelect` differs in the order of its loop-top loads, `fldz` first fits three, and
  the 13-byte pad (`jmp` over two `lea esp, [esp]`) is not a block of the source. Open: the end of
  `Prepend<u8>` in `ObjectCall` and `ObjectOwnerCall`.
- Both back edges jumping to the same loop top with no second loop header is one loop that returns from
  inside, not two nested `do while` loops (`NuQFntFindGlyphStart32` and its three siblings, which also
  made their callers exact).
- Stack cleanup not merged between two consecutive calls (`call A / add esp, 0xc / ... call B`, ours
  one combined `add esp`) means a block boundary between them: call A stood in both arms of an
  `if`/`else` and VC8 merged the identical tails (`SpeedBlur_Apply`).
- Two calls with the same argument registers are merged into one block placed at the site whose `if`
  body it is; they merge only when both sites use the same registers (`SuperCarry_SetTargetMom`).
- A call whose result test is shared with another call's (`call A / jmp L` where `L: add esp, 4 / test
  eax, eax / je skip` follows call B) is a separate guard of its own, `if (x == 0) continue; if (A() ==
  0) continue;`, not `x == 0 || A() == 0`: only the separate statement leaves the call's test as the
  same tail as B's (`Player_ToggleCharacter`, exact).
- An if/else that stores one of two constants to the same field becomes a `setcc` plus an add. Two
  stores that stay in their arms, with the next store once behind them, mean the address was still
  open at that point: an index or pointer variable that is assigned more than once is propagated only
  after the conversion. `port = 10;` followed by `captures[port].kind[2] = A;` / `= B;` keeps the
  branch, `captures[10]` gives the `setcc` (`PC_INPUT_RUNTIME::CaptureBinding`, exact).
