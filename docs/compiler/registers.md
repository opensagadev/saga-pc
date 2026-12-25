# Registers

## Two kinds of values

| kind | what it is | how it gets a register |
|---|---|---|
| variable | a value with two or more uses, or two or more assignments, after copy propagation: locals, reused parameters, common subexpressions, a pointer loaded once and used twice | by priority, first free register in a fixed order ([Variables: priority, then a fixed register order](#variables-priority-then-a-fixed-register-order)) |
| temporary | a value assigned once and used once: a field loaded for one store, a parameter loaded for one use, the address in `*p->q = 0`, a `setcc` result used as an index | the next register in a rotation ([Temporaries: the rotation EAX, ECX, EDX](#temporaries-the-rotation-eax-ecx-edx)) |

A local that is assigned once and used once is a temporary: VC8 substitutes it into its use, so naming
an intermediate value usually changes nothing. The exception is a value the compiler may not move: a
field loaded into a local *before* a store that might alias it stays a variable (`SetDrawGoldBrick`,
[Temporaries: the rotation EAX, ECX, EDX](#temporaries-the-rotation-eax-ecx-edx)).

A second use can be dead and leave no code. `NuQFntSetColour` copies the font to a local after its NULL
test, computes the print stream from that local with a `?:` (as `NuQFntMove` does, where the argument is
visible) and passes both to `NuQFntSetColourRS`, which ignores the stream. The stream is removed, but the
font has become a variable and takes no turn in the rotation: this made `NuTimeBarSetRender` and
`NuTimeBarSetRenderHorizontal` exact. The same argument without the `?:`, or computed from the parameter,
changes nothing. Look for it where a pointer takes one turn too many next to an inlined helper that has an
unused parameter.

## Variables: priority, then a fixed register order

Variables are allocated one at a time, highest priority first. Each takes the first register in its
order that no interfering, already placed variable holds.

- Live across a call: `ESI`, `EDI`, `EBX`, `EBP`.
- Not live across a call: `EAX`, `ECX`, `EDX`, then `ESI`, `EDI`, `EBX`, `EBP`.
- Needs a byte register (a `char` stored from it, a `setcc`): not `ESI`/`EDI`; across calls `EBX`.
- The return value prefers `EAX`. A shift count is forced into `ECX`, a dividend into `EAX`/`EDX`, a
  block copy into `ESI`/`EDI`/`ECX`. `EBP` is not available when the frame is aligned
  (`and esp, -8`).

**Priority** (read from c2.dll, `Spillcosts`) is a sum over the basic blocks:

    priority(v) = sum over blocks where v is referenced:      cost * pressure * weight
                - sum over blocks v is live through unused:   pressure * weight

- `cost` is 2 per reference in the block (an assignment counts like a use), less where the value could
  be a memory operand.
- `pressure` is the number of register candidates referenced in that block: the variables, and every
  integer constant and global or function address ([Constants in registers (U8)](#constants-in-registers-u8)).
  A constant with a single use counts too: it is dropped only after the priorities are summed. The
  constants of a loop body are loaded in the block in front of the loop and count there as well.
- `weight` is 1 in straight-line code and grows with loop depth. Measured for a lone variable against
  a straight-line use counted as 1: 4 per use in a loop plus 2 once for the loop, 12 plus 6 nested,
  16 plus 8 three deep. A use inside an `if`/`else`/`switch` arm counts in full.

So equal reference counts do not mean equal priority: a use in a crowded block weighs more, and a
variable live through blocks where it is unused loses priority. An `if` that splits a block, a moved
statement, or one more named value or repeated constant in a block changes the order of variables the
edit does not mention. Compare an `ESI`/`EDI`/`EBX` swap block by block, not by totals.

**Ties** (`OrderGlobregs`, `InsertInList`) go to the variable whose first definition comes earlier in
the code. The order of declarations without initialisers has no effect at all; the order of
initialised declarations matters only as the order of the assignments (I43). A full tie goes to the
candidate with the higher internal number ([Symbol ids and fragile functions](symbol-ids.md)).
For variables stepped in one loop body the order of the steps decides. `sub x, 1; ...; test x, x; jne` with
other steps in between, where ours has `jg` or a merged `sub; jne`: the decrement is a statement of its own behind
those steps, and a last statement that uses none of them stands before the test (`width >>= 1; height >>= 1;
levels--; size += level_size; } while (levels != 0);`, `NuTexLoadBmp`, exact).

**Register choice** (`ChoosePhysReg`) is the fixed order with one refinement: every register gets a
cost, and the first register of the order with the strictly lowest cost among those still allowed
wins. The cost of a register goes down when it would save a copy to or from an already placed variable
or a fixed register. It goes up for each candidate that interferes, is not placed yet and still earns
a register: by that candidate's own preference for the register, and by 100 times its benefit when the
register is the only one the candidate has left ([`EBX` against `EBP`](#ebx-against-ebp-the-byte-constant)).
With all costs zero this is "the first free register".

The saved copy is only seen for variables placed **before the costs were last calculated**. They are
calculated at the start of a pass and again each time a placed variable takes the last register of another one,
which is then split. That decides `value += NuStrLen("time") + 1; f(value);`: `lea edi, [edi+eax+1]` when such a
split comes between the old value and the advanced one (the trace shows `edi-1`), `lea eax, [edi+eax+1]` when not.
So a wrong register there is a question of priority: in `Action_Idle` and `GizActions_SetPickupVisibility` a split
comes first; `Action_SetScaleOverride` needs `processor` (30) placed before the advanced value (32), and a
trial that raised it gave retail's `lea`.

**A variable that gets no register** (`SpillOrDefer`) stays in memory when a register would not pay (a
parameter with `n` straight-line uses has the benefit `2n - 2`, so one use never earns a register) or
when none is left. In that case it is retried with fewer registers, deferred, and finally spilled
whole or **split** into one piece per block. A value in a register in one block and in memory in the
next is one split variable. A mid-function `push esi ... pop esi` around a value in retail, where ours
gives the value another register and pushes `ESI` at entry, is such a split: retail's value had the
lower priority and came last. `EBP` has no rule of its own: it is the seventh register (the fourth
across calls), so `EBP` used on one side only means one more value alive at once there, or another
priority order.

**Interference**: two variables need different registers when one is assigned while the other still
has a later use. The instruction order does not show it (VC8 reorders independent loads); the register
assignment does. Parameters start in their stack slot; one used once is a temporary at its use, one used
several times a variable from its first use. A local copy of a parameter is the same variable for the
allocator but a different operand for address ordering ([Base and index order in an address (U1)](#base-and-index-order-in-an-address-u1)).

**A callee-saved swap.** `ESI` and `EDI` swapped between two variables means their priorities are the
other way round in retail, or one of them interferes with a third value in retail and not in ours.
`GizBuildItMul`: retail has the player pointer in `EDI` and `amount` in `ESI`; reading `amount` before
the build-it pointer makes the player pointer overlap `amount`, and the function is exact with the
emitted loads unchanged:

```c
amount = player->player.big_jump_animation;
buildit = player->player.buildit;
completed = buildit->built_object_count - amount;
```

A counter that retail gives the earlier callee-saved register against a strength-reduced index was
post-incremented inside the call argument (`f(..., group++, ...)`), not by a `++group;` after the call
(`edpartInstanceOrphansMenu`).

### What counts as a reference (round 19, traced in c2.dll)

The allocator runs before identical code is merged, and its counts are those of the source as written:

- **A test written in two arms counts twice.** `PC_INPUT_RUNTIME::FindCommand`: retail keeps `axis`
  in `EDX` and `active` in `ESI`; ours had them the other way round with
  `else if ((active == 1 || active == 2) && axis == code)`. The trace gave `axis` -10 against 2 for
  `active`, 12 short: one more reference in a loop block and one block less to live through. Written
  as two arms the function is exact, and the emitted compare is still a single `cmp edx, ebp` because
  VC8 merges the two arms afterwards:

  ```c
  } else if (active == 1) {
      if (axis == code) {
          return action;
      }
  } else if (active == 2) {
      if (axis == code) {
          return action;
      }
  }
  ```

  So when a variable sits one or two places too low in the order `EAX`, `ECX`, `EDX`, `ESI`, `EDI`,
  `EBX`, `EBP`, look for a merged test or statement (`a || b` in front of a shared test, a `case 1:
  case 2:` pair, a shared tail) that the original wrote once per arm. The operand order of a compare
  of two variables is the written one (`active == mode` gives `cmp esi, edi`).
- **A reused local is one candidate per lifetime.** `j = a->index; p = &t[j]; for (j = 0; ...)` gives
  two candidates, and the first, with one definition and one use, is substituted into its use like a
  local of its own. Reusing a name does not turn a temporary into a variable.
- **Uninitialised locals filled through pointers by an inlined helper** (`GetCommand(action, &mode,
  &axis, &button, NULL)`) are loaded from the stack at entry and tie in priority; the trace lists them
  in the order the helper stores them. All six declaration orders of the three locals compile the
  same.
- A strength-reduced index (`p->entries[i]` turned into an offset that advances by the element size) is
  no reference to `i`: only the increment and the loop test count for it.
- **An assignment written in two arms counts twice too, and lowers the benefit.** `CharConfig_ConfigureAll`:
  retail keeps `pak` in its stack slot, ours gave a piece of it `ESI` with a benefit of 2. With
  `if (CHARPAK != 0 && permanent != 0) { pak = load; } else { pak = NULL; }` written as nested `if`s, each
  with its own `pak = NULL;`, the piece gets no register and the function is exact, tail merges included.
  VC8 merges the two clears afterwards, so only the registers show the second one. Look for it when a
  value that has a default is in a register in ours and in memory in retail.
- **A loop limit tested in the condition costs other blocks than a `break`.** `AddVariableShotDebrisEffectTimed5`:
  `while (time <= end) { if (++i >= 100) { break; } ...` gave `EDI` to `position`; with
  `while (time <= end && ++i < 100)` `position_delta` gets it, as in retail. The instructions of the loop head
  are the same. In the same function a value computed in both arms of an `if` (merged afterwards) got its
  retail stack slot, which one shared statement after a ternary did not, and one counter reused for all outer
  loops was 1 compiler temporary less, which turned the last float pair.
- **A `done` flag in the loop condition against a `break` behind the switch.** `Minicam_Update`: with
  `if (done) { break; }` behind the switch and the step in the `for` header, a piece of `focus` that spans the
  loop head and the code behind the loop had a benefit of 2 and got `ESI`, reloaded in every case. Retail keeps
  it in its slot. `while (!done && command < count)` with the step written at the end of each case that goes on
  makes the function exact: VC8 threads the flag away in both forms, but the second cuts that piece at the loop.
  The step per case alone put the reload of the counter in its place and left `focus` in `ESI`. Try the pair
  when a value is in a register across a command loop in ours and in memory in retail.
- **A call result passed straight on is no candidate; through a named local it is one.** `InitStatusScreen`:
  `AddStatusStage(p, stage, AddGoldBrickMessage(p, n))` in two arms against `gold = AddGoldBrickMessage(p, n);
  AddStatusStage(p, stage, gold);`, as the sibling blocks write it. With the local each arm adds a candidate
  (benefit 2, `EAX`), and `area`, which only lives through those arms, drops by 2. That is enough to
  change registers in the whole function, from the prologue on: the nested form gives 0 `EBP` and -1 `EBX`,
  retail and the local form the reverse. Look for it when the long-lived values have the wrong registers
  and one block nests a call that its siblings store first.
- **A zero in `EBX` while `EDI` is never saved: another constant held `EDI` and lost it.** A constant with
  a benefit of 1 is coloured, costs more than the `push`/`pop` it needs, and goes back to immediates; the
  constant 0, coloured after it, keeps `EBX`. `StarFighterTarget`: -1 is stored twice (the first arm and the
  default) and the array pointer is set in front of the default stores, so -1 finds `ECX` taken and gets
  `EDI`. With `= (i16)target_id` in the arm the benefit is 0; with the pointer set last -1 gets `ECX`.

### `EBX` against `EBP`: the byte constant

A constant that is used as a byte operand (`test byte ptr [mem], 8` from `(p->flags & 8) != 0`, also
`& 1`) inside a loop is a candidate with benefit 1, and when it lives across a call the only register
it may take is `EBX` (`ESI`, `EDI` and `EBP` have no byte half). It never gets the register, but while
it waits it adds 100 to the cost of `EBX` for every variable that overlaps it. So in a function with
such a test and four values across calls, the third value takes `EBP` and the fourth, which has nothing
else left, takes `EBX`: the reverse of the plain order. Without a byte test the third takes `EBX`.

- `EBX` and `EBP` swapped between two variables in such a function is therefore the same thing as an
  `ESI`/`EDI` swap: the two variables have the other priority order in retail. Compare their blocks.
- The field's type does not matter (`u8`, `i8`, `u16`, `u32`, `i32` and a bitfield all give the same
  byte candidate), nor does the spelling of the test.
- Open cases of this kind, both with the two priorities 6 and 16 apart and no natural rewrite found:
  `Door_FindByIndex` (`world` -20, `position` -26; retail has `position` first) and `CutTriggerSetTest`
  (`pos` -20, `i` -36; retail has `i` first). A ternary for the matrix argument in the second gives
  one call and other code.
- **A byte compare outside a loop does it too when the constant is shared.** A constant is one
  candidate per value for the whole function. `WorldInfo_Reset` stores -1 into several fields and
  tests the `i8` field `area_index` once, before the calls. Written `(u8)LDataList[i].area_index != 0xff`,
  the test has a constant of its own (0xff is another value than -1) and nothing changes. Written
  `area_index != -1`, the test uses the same -1 candidate as the stores; that candidate now spans calls
  with a byte use, is allowed only `EBX` and adds 700 to `EBX` for every overlapping candidate
  (traced). `start` (priority 46) then takes `EBP` and `level_index` (19) `EBX`, retail's assignment,
  and the function is exact. Both spellings emit the same `cmp byte ptr [...], 0xff`. So for an
  `EBX`/`EBP` swap, look for a byte compare whose constant equals a constant used elsewhere in the
  function (a -1 or 0 store, a loop bound), and for a cast that splits it off.

### Tracing a function

`python3 tools/matching/c2trace.py registers <unit> <function>` (needs gdb) compiles the unit with a
patched scratch copy of the compiler and prints what the global allocator decided in our build, one
table per pass. Each register class (float first, `gf0`.. are the float pseudo registers, then
integer) has a first allocation and, when candidates were split, retry passes over the same list for
the pieces; the title gives the kind and the line range of the pass's blocks. One row per candidate in
list order with its source name (a parameter, local, global or static by name, a constant by value,
`&name` for an address, a compiler temporary by its defining tree), priority, uses, benefit, the tie
field, the register it got (`none`, `split`: cut into pieces for a retry pass, `memory`: spilled) and
why: benefit not above 0, deferred or put back on the list, split around a candidate, no register
left, and `lost esi to index` for each register another candidate took while this one waited. A
constant's benefit is broken down by use (line, memory operand or not, block weight, the load
subtracted), and a table lists every constant that got a register. `--scratch` adds the scratch
temporaries in code order with what each holds and its turn in the `EAX`, `ECX`, `EDX` rotation (or
`hint`). Lines count from the function's opening brace, the compiler's line 1.

Reading it: find retail's assignment from the listing, then the two candidates that must change
places, and run `--compare A B` on them (below). A reference is `2 x pressure x weight`, a block lived
through costs `pressure x weight`; look for a source form that adds or removes exactly the missing
points. If the priorities already agree with retail and a preference weight decides, find the waiting
candidate behind the weight. On equal priority the larger tie field goes first, then the later
candidate number.

### Two variables, block by block

`c2trace.py registers <unit> <function> --compare A B` (names as in the table, or `#num` for one of
several lifetimes of a name; `--pass N` picks the pass) prints, for each basic block where A or B adds
or loses points (`--all-blocks`: also those where both add 0), its source lines, pressure, weight, what one reference is worth there, the
contribution of each (`live`: lived through unused, `.`: absent), their difference and the running gap:

```
pass 4: A = slot (#c) priority 623 -> edi; B = blank (#32) priority 82 -> none; A - B = 541
  block  lines           pressure  weight  ref=2pw  A         B         A-B   running
     93  1912-1914              5       2       20  live -10  live -10  +0    +509
     95  1915-1916              4       2       16  live -8   +16       -24   +485
     98  1921-1923              9       2       36  +72       +36       +36   +521
```

Reading it: the two variables only move against each other in the blocks where one is referenced or
live and the other is not; the rest cancels. For each of those blocks ask what the source could have
had there: one more reference of the variable, or one more candidate in the block (each adds
`2 x weight` per reference of everything else in it and takes `weight` from everything that lives
through it). On equal priority the candidate with the earlier first definition goes first; parameters
whose loads are hoisted into the same block go from the last parameter to the first.

- **`return K;` written in each arm.** A constant in a block is a candidate of that block. `if (c)
  { p->m = a; } else { p->m = b; } return 1;` has the two stores in blocks with pressure 1 (the
  pointer alone); with `return 1;` at the end of each arm the 1 is in both blocks, the pressure is 2,
  and each reference of the pointer there is worth 4 instead of 2. The emitted code is the same
  (VC8 copies the return into both arms anyway). `Action_ResetTimer`: `processor` -1 against `packet`
  0, retail has `processor` first (`EBX`); the lines above show the only blocks where they differ, 13
  and 14, the two stores of the timer. With `return 1;` in the arm and again behind it `processor`
  has 3 and the function is exact. So when the variable that should win is stored or read in the
  closing arms of the function, look for a `return K;` (or another constant statement) that the
  original had in each arm.
- **One mask in the code can be several flag tests in the source.** `(flags & 4) == 0 && (flags & 8) == 0
  && (flags & 0x10) == 0` compiles to the one `test byte, 0x1c` of `(flags & 0x1c) == 0`, but the tests are
  joined only after the priorities are summed: each one is a block of its own, and a value that lives
  through it loses `pressure x weight`. `GameObjectStuffAfterAnimation`: the blade state (84) had to go
  behind the combo branch (80); with the mask split into its three flags it does, and the function is
  exact. Look for a raw mask of several flags, each set or tested alone elsewhere, near the pair.
- **A helper body with `a || b` in front of one statement can be two arms with the statement in each.** The two
  arms are merged after the priorities are summed, so the helper's own code is the same either way, but every
  inlined copy of its parameter gets one more reference. `NuToUpper` with the letter range and the `>= 0xe0`
  range as `if`/`else if` (as `NuToUpperW` writes it) takes the second character of `NuStrICmpWC` from 64 to 72,
  past the loop's guard temporary (68), and that function is exact; `NuToUpper` was exact in both forms. When a
  register differs around an inlined helper, check the helper's shape first, also when the helper is exact.
- **A global stored in several arms and read once behind them is a register candidate, even when it gets no
  register.** It counts as one more candidate in every block that stores it and in the block that reads it, and
  the first conditional store adds a block of its own for the load of the old value. `PcConfigureInputGraphicsCaps`
  stores the shader model in four `if`s and then saves it in a local: the candidate cost the pixel version 6 points
  and gave the saved class 4, which swapped `EDX` and `ESI`. The retail registers need the stores not to be
  forwarded to the read. No plain form does that (struct member, array element, static member, union, inline
  setter or getter, pointer or reference to the global all stay candidates); the function is exact with the stores
  through a `volatile` pointer, marked as an assumption. A second read of the global beside the copy is no way
  out: it gives the global a register.
- **A global read beside its own local copy changes the register order without changing the code.** With
  `TERRAIN_SET *terrain = CurrentTerrain;` at the top, the five array sizes read as `CurrentTerrain->max_groups`
  instead of `terrain->max_groups` compile to the same loads, but the base of the group array wins its tie against
  the group type and takes `EBX` (`TerrainSkinRebuildIndex`, exact). It works only where no store in between can
  change the global: later in that function the same change makes a real second load. Try it when the trace asks
  for a little more priority in the entry block.
- **One shared loop step in the code can be a step in every arm of the source.** `if (reject) { ++index;
  ++light; continue; }` for each of four tests, with the same two steps at the end of a `while` body, is
  merged into one step, but each copy is counted first: `index` (224) had to be coloured before the byte
  pointer (416). `IndexLights` is exact with it; the `for` header, one joined test, and `continue` guards
  under a `for` header all leave the registers wrong. In a line listing of an older build, tests that stand
  five lines apart with a step in between show this form.
- **`if (x == NULL) continue;` at the top of a `for` body and an enclosing `if (x != NULL) { ... }` do not
  colour alike**, although the jumps come out the same. In `Action_CreateCreatures` the guard kept the
  constant 0 in EBP through the member loop and `count` in EDX; with the enclosing `if` zero is pushed as an
  immediate, `count` stays in memory and 640 differing lines fall to 63. Try it first when a constant 0
  holds a saved register across a long loop body in ours and not in the original. `Bolts_Update` fell from
  162 differing lines to 8 when the `continue` guards of its two arms became enclosing conditions; doing the
  same to the guard at the top of the loop changed nothing.
- **A parameter is one lifetime per group of uses**, unless the function is `static`
  ([Where a parameter is loaded](#where-a-parameter-is-loaded-round-75)). A parameter used only
  inside a loop is loaded in front of that loop and does not exist before it; used in two loops that
  do not reach each other (the arms of an `if`) it is two candidates. `CutSceneFindModel`: ours had
  `name` as two pieces of one reference each (2 and -8, both `EBX`) in front of `character_id` (-11,
  `EBP`). Retail loads `name` once in the entry block, into `EBP`: one lifetime over the whole
  function, which sums to about -16 and comes after `character_id`. The function is `static` in
  retail and exact with that one word.
- **A full tie between parameters** is not a block question. `DrawMenuButtonPromptsEx` (open): `red`,
  `green`, `blue` and `alpha` are passed on three times each, all four have priority 26, and the
  three registers left go to `alpha`, `blue`, `green`; retail has `red`, `green`, `blue`. A
  micro-test gives ours for parameters whatever the order of the arguments or of copies into locals,
  and retail's assignment when the four values are locals assigned in the order red to alpha (members
  of a structure filled in front of an inlined call). What would number the four the other way round
  in the original is not found.
- `Attractos_Reset` (open): `index` 177 against `progress` 174, retail has `progress` first. The body
  of the `if` (pressure 11, weight 2) gives `progress` 176 for four references and `index` 132 for
  three; the increment block gives `index` 40 and costs `progress` 10. One more candidate in the body
  (+4 for `progress`), in the block of the call and the `progress` test (+6), or one fewer in the
  increment block (+10) would turn it. Named word and mask locals, `? 1 : 0`, the order of the four
  statements, a `while` loop, nested `if`s and a `void *` parameter with a cast local leave the two
  where they are; `index < 32` first and `&world->attractos[index]` change the code.
- `Door_FindByIndex` (open, see above): `world` -20, `position` -26; they differ in the blocks of
  `if (position == NULL)` (pressure 2) and of the distance call (pressure 3), and in the loop's
  increment block (pressure 5, `world` +20). One more candidate in either of the first two would
  make it a tie, which `position` wins.

### Callee-saved swaps that are not priority questions (round 84)

Four of the listed "same values, other registers" cases were traced. In none of them was the cause a
count of references; each time one statement had another form, and the swap was its side effect.

- **The result is spilled where ours has it in a register or as constants**
  (`NetworkObjectManager::Acquire`, `ThermalDetonator_MoveCode`). The final `return result;` is copied
  into its predecessors only up to eight of them
  ([The copy limit](control-flow.md#the-copy-limit-eight-predecessors-round-84)). With nine or more
  the result is one variable with all its assignments; it has the lowest priority (one reference per
  arm, live through everything) and gets no register when four values are live across the calls. In
  ours the copies had cut it into constant pieces, and the piece with the initial zero took a free
  register in the first blocks (`xor esi, esi` at the entry, `lea eax, [esi+1]`).
- **Values set in registers, stored to slots one block later and read from the slots inside a loop**
  (`CustomiserDrawNameEditor`). Retail sets `red`, `green`, `blue` in the two arms of an if/else in `ESI`,
  `EBP`, `EBX`, pushes them from the registers in one branch, and in the other stores all three in source
  order in the first block, then reads the slots in the loop. Ours wrote the constants to the slots in one
  arm or stored before the branch. The stores are the definitions of saved copies (`i32 old_red = red;`
  ...) and the loop assigns the variables themselves (`red = 255;` in one arm, `red = old_red;` in the
  other) before the shared call. A copy whose source is assigned again while the copy is live is not
  propagated, so the copies are candidates of their own that get no register, and the original variables
  have short lifetimes that take the registers. A plain copy of a variable that is never assigned again is
  propagated away and changes nothing. The allocator's split of one long-lived variable never gives this
  picture: its store goes to the block where the arms join.
- **A pointer stepped in the `for` header against one taken from the index in the body**
  (`Action_SetOpponent`). `candidate = Obj; for (i = 0; i < HIGHGAMEOBJECT; i++, candidate++)` loads
  `Obj` in front of the loop guard and makes the bound a variable with a higher priority than the
  `type` local next to it; the bound then avoids `EAX` (the `type` candidate still wants it), takes
  `ESI`, and every callee-saved register of the function moves by one. Retail loads `Obj` behind the
  guard (`test eax, eax / jle skip / mov edx, [Obj]`), has the bound in `EAX` and the compared field in
  a callee-saved register: `for (i = 0; i < HIGHGAMEOBJECT; i++) { candidate = &Obj[i]; if (...) {
  opponent = candidate; break; } }`. The sign to look for is the place of the global's load, in front
  of or behind the zero-trip test (`/tmp/claude-0/wt1-scripts/r84/guardscan.py`).
- **A hand-written down counter** (`Batarang_FindTarget`). Retail zeroes the counter's register behind
  the first loop and uses it for every zero in the stretch up to the second loop, register compares
  included (`xor edi, edi / cmp ebx, edi / cmp ebp, edi / mov [slot], edi / cmp [automatic], edi /
  mov edi, 10`), and the second loop ends in `sub edi, 1 / jne`. That is `for (i = 0; i < 10; ++i,
  ++detonator)`: the zero piece ends at `i = 0` and shares the register of `i`
  ([Zero in a register](#zero-in-a-register-three-sources-and-what-decides-round-81), source rule 1),
  and VC8 turns the unused index into the down counter itself. Written `for (i = 10; i != 0; --i)` the
  zero has nothing to end at, stays an immediate, and the loop ends in `sub / test / jne`. The order
  of the three `xor` at the top followed the order of the `= NULL` statements (`first_object` before
  `nearest_object`), and the two `-1` stores the order of the initialised declarations.
- **Bytes read from a stack copy of a field** (`mov eax, [data+30h]; mov [esp+10h], eax; movzx edx, byte
  ptr [esp+13h]`) do not prove a `u8 *` into a local: a field written out at every use (`data[i].colour & 0xff`,
  `(data[i].colour >> 8) & 0xff`, `>> 16`, `>> 24`) is one shared temporary, and where it is spilled VC8 reads
  the shifted bytes from its slot. `NuLgtLaserDraw` is exact with the `i32` field at each use; every form with
  a `colour` local put the spill store on the wrong side of the first `and`.
- **A value retail spills that ours keeps** can also be an array: `PC_CONTROL_SCREEN::Update` (open)
  has a two-element local array of button words in retail (`or dword ptr [esp+ecx*4+0x14], 0x2000`,
  frame 0x14) where ours has a scalar in `EAX`; with the array the loop is retail's, but `device` is
  still in a register in ours and in memory in retail, and the percentage falls (not landed, diff in
  `/tmp/claude-0/wt1-scripts/r84/control_setup_buttons_array.diff`).

- **An inner list walk written as a `while` with the step in every arm, not as a `for`**
  (`NuDisplayListRndrSpecial`). Retail has the outer counter in `ESI` and the object pointer in `EBX` around
  an inner loop over a material chain; ours had them the other way round, and a zero in `EBX` from the test
  in front of the loop on (a consequence: the constant shares the counter's register). Both values are split
  around the inner loop and come back as small pieces. The pointer overlaps another pointer's `ESI` in front
  of the loop, so it had been cut along the `EBX` regions, with the whole inner shadow loop as a hole; the
  counter only had the hole of the innermost body. Pieces that get no register are then cut at every block
  that is entered both from a hole and from the piece (`ForceNoAirlocks`). With
  `for (; material != NULL; material = material->next)` every `continue` and the end of the body reach one
  step block; the pointer's piece was entered there from its hole and lost the inner loop one cut before
  the counter's, came back first (-4 against -30) and took `ESI`. With `while (material != NULL)`,
  `material = material->next;` in front of the `continue` and again at the end of the body, the skip arm
  has a block of its own, both pieces keep the inner loop for one more cut, come back together, and the
  counter (8) goes in front of the pointer (-4). VC8 merges the two steps afterwards, so the instructions are
  the same in both forms. Try it when two values that live across an inner loop with a `continue` have
  swapped callee-saved registers and the trace shows them cut in different passes.

So before comparing priorities of two swapped variables, check these three signs first: what sets
`EAX` at each `ret`, where a loop's base pointer is loaded, and whether a constant-count loop ends in
`sub / jne` or `sub / test / jne`.

**A pointer parameter whose register becomes the loop cursor (round 85).** Retail loads a pointer
parameter into a callee-saved register at the entry, uses it for the code in front of a loop, keeps
stepping that same register as the loop's cursor (`mov ebx, ebp / add ebp, 0xc` at the bottom), and
reloads the parameter from the stack behind the loop (`mov ebx, [esp+N]` for `points[index]`), where
ours keeps the parameter in one register and copies it (`mov ebx, esi`). That is a cursor local
assigned right after the guard (`current = points;`) and used instead of the parameter in the code
before the loop; the parameter is then referenced only behind the loop and gets a lifetime of its own.
Values that retail computes behind the loop's zero-trip test (`lea ebp, [ebx+0xc]`, `1.0f - step`)
were written inside the body and hoisted to the preheader: `next = &points[index + 1];` at the top of
the body with `current = next;` at its end, `f32 phase = 1.0f - step;` in the body
(`DrawRopeCurved`, exact; also `++sample, phase -= step` in the inner `for` header for the slot order,
and `2.0f * phase * complement` for retail's `fadd st(0), st(0)`).

The same shape without a cursor local (round 86): retail computes an element pointer (`lea ebx,
[esi + 0xb4]`) behind an inner loop's zero-trip test, in the register that held a parameter before
the loop, and reloads the parameter from the stack behind the loop, where ours computes the pointer in
front of the test and keeps the parameter in another register. The original indexed the element in
the body (`&spinner->arms[arm_index].matrix`); VC8's strength reduction then puts the pointer in the
preheader behind the test. A cursor assigned before the `for` and stepped in its header is computed
in front of the test and changes which register the parameter gets (`GizSpinner_Draw`, exact). Scan:
`/tmp/claude-0/wt1-scripts/r86/cscan.py` (preheader instructions ours has in front of the guard).

**A member's address kept in a register (`lea edx, [eax+0x78]`, then `[edx]`) for no visible reason.** Ours
folds it into `[eax+0x78]` at each use. The base was two variables with one value: a list head that is
changed later, and a copy of it taken in front of the first access. `RippleAlloc` is exact with
`node = next_free;` followed by the unlink written on `next_free` (`next_free->next->previous = ...;
next_free = next_free->next;`) and the insert written on `node`. With one variable for both, or with the
copy taken at the declaration, the address is folded.

### Where a parameter is loaded (round 75)

Read from c2.dll (`Globregs`: `ReachingOccurGenKill`, `GrgPropagateSetsForwards`,
`GrgPropagateSetsBackwards`, `AvoidAirlocks`, `Enterloads`) and traced block by block (`gta`, filed
with the tracer scripts: per block the references, the assignments, and the set of values in a
register at its start and end, then every load `AvoidAirlocks` moves).

1. **A value is in a register in the blocks between its references.** A block belongs to the
   lifetime when a reference reaches it from above *and* a reference is still ahead of it (two
   union data-flow passes, the results intersected). A parameter that nothing assigns has no
   reference at the function entry, so its lifetime starts at its first use, and two groups of uses
   with no path from one to the other are two lifetimes with a load each.
2. **A load in front of a join moves up to the common dominator.** Where the value is in a register
   at the start of a block with two or more predecessors but not at the end of one of them, the load
   goes to the end of the nearest block that dominates both (`GrgFindNearestDominator`), and the
   lifetime is extended over the blocks between, unless one of them assigns the value
   (`CanExtendLiveness`). A loop is the plain case: its header has the block in front of the loop
   and the latch as predecessors, and the load goes into the block in front. A parameter used in a
   loop and again behind it is loaded in front of the loop's zero-trip test for the same reason.
   A first use that itself stands in the join block is loaded there and nothing moves.
3. **In a `static` function every integer or pointer parameter has a reference at the entry.**
   When the function may take its arguments in registers (`MdmAllowFlexParams`: internal linkage,
   address never taken; [Static functions](#static-functions)), `ReachingOccurGenKill` puts an
   entry load of every such parameter into the first block. The parameter is then one lifetime
   from the entry to its last use. Those that end in `ESI`, `EDI` or a scratch register arrive in
   that register. Those that end in `EBX` or `EBP` are pushed by the caller and loaded in the entry
   block; those that get no register over the whole function stay in memory and are read from the
   stack at every use, loops included.

**Source rule.** Retail loads a stack parameter into `EBX` or `EBP` in the entry block, in front of
the first branch and without a use there (`push ebp / mov ebp, [esp+N]` between the first test and
its jump), where ours loads it in front of each loop or in each arm; or retail reads a parameter
from the stack inside a loop where ours gives it a register in front of the loop. The function is
`static`. Every caller pushes all arguments on both sides, so nothing else shows it. Exact with the
one word: `CutSceneFindModel`, `NuSpecialFindDisplay` (`handle` in `EBP` from the entry, `name` in
memory), `LocalGetNearestLocator` (`count` and the locator array from the entry, `position` in
memory), `routeEditor_AddToRoute`, `antinodeEditor_GetNearestAntinode`, `AIScriptCopyConditions`,
`AIScriptCopyActions`, `SuperCarry_TurnBlowupBackOn`, `PlayerOpponent`, `MakeWingFormation`,
`Asteroid_AddParts`, `HubGoneThroughDoor`. `DrawParaphernalia` got retail's entry and was made
exact by the two rotation fixes below; `PostGaussianKernel` gets retail's entry and stays open
(retail has an `and esp, -16` frame that no local explains).

The other direction is evidence too: retail loading a parameter from the stack into `ESI`, `EDI` or a
scratch register at the entry where a `static` version of ours receives it in that register means
the function was not `static` (`PlaySfxByIdEx`, `NuPPUnpack`, `creatureEditor_CalculatePos`,
`DrawRopeCurved`), even when `static` lowers the count of differing rows.

What does not join the lifetimes (micro-tests on the two-loops shape): a local copy of the
parameter, also `const`, also from a `void *` or `int` parameter with a cast, also `&name[0]` (the
copy is propagated away); an array parameter; a copy that is assigned again in one arm with the same
value; a parameter modified behind its last use. A copy survives only when the parameter is
`volatile` or its address is taken, which no function here does.

Working notes:

- The compiler accepts a `static` definition behind the header's plain prototype and keeps the C
  name, so the header stays as it is. Removing the prototype of `LocalGetNearestLocator` from its
  header flipped the fragile `BlockadeRunnerDEjectCreature` ([Symbol ids](symbol-ids.md)). A
  definition marked `extern "C"` with no prototype gets a C++ name when it becomes `static`: update
  its row in `config/symbols.csv`.
- A `static` function with one caller that is small enough is inlined and loses its out-of-line
  copy. Where retail has an out-of-line copy that nothing calls (`AIPathSpecialRouteReaches`,
  `ChrisAnakinCUpdate`), the function was not `static`.
- Candidates are functions that only their own unit calls and whose address is not taken. Of 164
  such functions that differ, twelve became exact and two moved closer. Most of the others are
  unchanged or change their calling convention away from retail's, so there the function has
  external linkage; a few large ones move by a few instructions but load a parameter from the stack
  in retail where `static` passes it in a register (`PlaySfxByIdEx`, `NuPPUnpack`,
  `creatureEditor_CalculatePos`), so they are not `static` either; `PlatformChecks` gets no closer
  with `static` and stays external.

### Static functions

VC8 gives a function its own calling convention when it has internal linkage, its address is never
taken and its body is compiled in the unit. The convention is decided in the **callee**, after the
callee's own register allocation, and every caller follows it. Measured with probe files and confirmed
on `GizActionNextLocator`, `ShadowSegmentClip` and `NuMtlLookupVariantPC`:

1. **Candidates.** A parameter is a candidate when the allocator keeps it in one register from the
   function's entry: the parameters are ordinary variables there ([Variables: priority, then a fixed
   register order](#variables-priority-then-a-fixed-register-order)), so the register is the one the
   priorities of the callee's body give it. A parameter used once is a candidate too if a register is
   free from the entry to that use.
2. **Eligible registers.** `ESI`, `EDI`, and **two** of `EAX`, `ECX`, `EDX`. Never `EBP`. `EBX` and the
   third scratch register carry arguments only in a unit that compiles no function with an aligned frame
   (`and esp, -16`); there the limit is four register arguments in all. One aligned-frame function
   anywhere in the unit, before or after, switches the whole unit, and `<xmmintrin.h>` (included by
   `common.h`) compiles such functions into every engine unit. So in practice: at most `ESI`, `EDI` and
   two scratch registers.
3. **Who gets the two scratch registers.** The parameters are walked from the **last to the first**;
   the first two that live in a scratch register keep it. An earlier parameter that the allocator also
   put in a scratch register is pushed by the caller and loaded into that register at the callee's
   entry (`mov eax, [esp+4]`). The same walk applies the limit of four in a unit without aligned frames.
4. **Always on the stack**: `float` and `double`; a structure passed by value, whatever its size; an
   8-bit parameter that lives across a call (`ESI`/`EDI` have no byte half); a parameter whose address
   is taken; a parameter that ends in `EBX` or `EBP`; a parameter that is not in its register at entry
   (first used behind a call in a scratch register, split, or sharing its register with a value that is
   live earlier). A 16-bit parameter arrives in the register and is extended in the callee
   (`movsx esi, si`).
5. **Not passed at all**: a parameter the callee never uses. The caller neither pushes nor loads it.

What has no influence: the callers (their number, their argument expressions, which registers they
have free), pointer against integer types, and the position of a parameter in the list beyond rule 3
(a self tail call becomes a loop and changes nothing). Taking the function's address anywhere in the
unit gives it the plain stack convention.

`void f(V *out, const V *a, const V *b)` with equal use counts keeps `b` in `EAX` and `a` in `ECX`;
`out` lives in `EDX` but arrives on the stack. `V f(const V &a, const V &b)` receives `a` in `EDX`, `b`
in `ECX`; the hidden result pointer counts as the first parameter and is loaded from the stack into
`EAX` (I55, U5).

The front end matters for an aggregate result. The quaternion blend and interpolation helpers in
`numath_includes.cpp` return a `NUQUAT`: compiled as C, the result pointer arrives in `EAX` and one
input is loaded from the stack; compiled as C++, the result pointer is loaded from the stack into
`EAX` and both inputs arrive in registers, as retail shows. Restoring the C++ unity file while keeping
its C APIs under C linkage preserved all 287 existing function bodies and recovered the SIMD helper
copies. A calling-convention annotation would conceal the wrong source language.

**Reading a difference in the convention:**

| retail against ours | cause | fix |
|---|---|---|
| another parameter in the same callee-saved register, ours loads retail's from the stack into `EBX`/`EBP` | the two parameters have the other priority order in the callee | the callee's body: reference counts per block. `GizActionNextLocator`: retail has `object` in `EDI` and `set` in `EBP`, because the loop reads `set->locator_count` once into a local (`lea ecx, [edx-2]` behind a store shows the reuse) |
| the parameters in `EAX`/`ECX`/`EDX` are the same, but another one of them is pushed | parameter order (rule 3) | reorder the parameter list and the calls: retail's pushed one is the earliest of the three. `ShadowSegmentClip(start, end, point, ...)` |
| a scalar that retail pushes and loads in front of the loop (`push esi` at entry, `mov esi, [esp+8]` behind the first call), ours passes in `ESI`/`EDI` | the parameter is a structure passed by value | a one-member struct type for it. `NuMtlLookupVariantPC(NUMTL *, NUVERTEXDESCRIPTOR)`; there VC8 also stopped inlining the helper, so a `noinline` mark on such a helper is a hint |
| a small vector helper: retail has `a` in `ECX`, `b` in `EAX`, the destination loaded from the stack into `EDX` and no pointer returned; ours has `a` in `EDX`, `b` in `ECX`, the destination in `EAX` | ours returns the struct by value (the hidden result pointer prefers `EAX`); retail's is `void f(V &out, const V &a, const V &b)` | the signature. `RtlVuVecAdd`/`Sub`/`Scale`; the same 29-byte copies exist in `edlevelall.cpp` (as `operator+`, `-`, `*`), `nu3d_includes.cpp` and `nu3d_pc_includes.cpp` |
| every argument pushed, callee reads the stack | the function is not `static`, or its address is taken | linkage (`getnextdatapoint`) |
| the same registers, another assignment among `EAX`/`ECX`/`EDX` | allocation order of the callee's variables, locals included | the callee's body, as for any register swap; with equal counts the last parameter gets `EAX`, the one before it `ECX`. `NuAllocManagerSplit`: `allocated` in `EAX` once an inlined helper was two statements (`&=`, `|=`) and two updates were in retail's order; the parameter order had no effect |

- The convention follows the callee's body. A caller that pushes an argument retail passes in a
  register is fixed in the **callee**: a callee with the wrong block structure takes that parameter
  on the stack and every caller differs. Fix the callee first; the callers follow
  (`EduiProcessMenuInteract` made `eduiProcessInteracts` exact unchanged).
- A local that reuses a dead parameter's stack slot (`mov ebp, [esp+14h]` / `mov [esp+14h], 0`) shows
  that this parameter came on the stack although it lives in a register, so it lost against another
  parameter: one stack slot less in the frame than ours is the visible sign (`sub esp, 8` against
  `sub esp, 0Ch`).
- Parameters modified in place keep their incoming register: `x <<= 4; y <<= 3;` on the parameters
  shifts the argument registers (`EduiDrawDisabledItem`); copies (`i32 left = x << 4;`) do not.
  `name -= 2` gives `sub eax, 2`, a copy `p = name - 2` gives `add eax, -2` (`FS_PrevNameLen`).
- A small file-local helper whose pointer parameter arrives in `EAX` in ours, while retail reads it
  from the stack, is not `static` in retail (`getnextdatapoint`).
- To measure: a C file that includes `nu2api/nucore/common.h` (for the aligned-frame regime), static
  `__declspec(noinline)` callees that store each parameter to a different global, and one caller each
  that loads the arguments from globals; the caller shows which arguments are pushed.

### SSE values (`__m128`)

`__m128` variables go through the same allocator: `c2trace.py registers` lists them as class 6, with `r84` for
`xmm0` up to `r91` for `xmm7`. The copies a two-operand instruction needs count as references, a variable
that is assigned again is a new candidate per lifetime, and a value takes the lowest free register that no
overlapping value holds. A local with one assignment and one use is still moved to that use, also past other
statements; a sum built in steps (`a = _mm_add_ps(a, b);`) can keep its operands where the source has them.

`NuQuatMulAligned`: with `lo, hi` of one pair unpacked before the other pair, the second low half was placed in
`xmm1`, already free, and pushed the first high half into a copy of its own. Both low unpacks in front of both high
ones make the values overlap, the second low half goes to `xmm3`, and the function is exact.

## Temporaries: the rotation EAX, ECX, EDX

Read from c2.dll (`RegSimpleAssignBody`, `RegAssign`). Temporaries are assigned after the variables,
in one pass over the function in layout order, with a pointer that starts at `EAX` and is never reset
(not at a call, a branch or a block boundary). For each temporary:

1. **Hint, no turn.** A plain copy from a register hints that register; an address computation with
   only a base register hints the base; a value that must end in a fixed register (return value, call
   result, shift count, dividend) hints that one. A free hint is taken and the pointer does not move.
   A busy hint means a normal turn.
2. **Turn.** The first free register from the pointer on, among `EAX`, `ECX`, `EDX` only; the pointer
   moves behind it.
3. **All three busy.** The first free of `ESI`, `EDI`, `EBX`, `EBP`, without a turn.
4. **Nothing free.** The register whose next use is farthest away is spilled.

Round 78: a call result passed straight on (`EdFileRead(name, EdFileReadChar())`) takes a turn for its
`movsx`; read into a local first (`length = EdFileReadChar(); EdFileRead(name, length);`, the form the
sibling loaders use) it stays in `EAX` (`edpush_Load`, together with removing a field-copy local
`gizmo_sys = world->gizmo_sys`).

```c
void f(int a, int b, int c, int d, int e) {
    if (A) B = a;    /* mov eax, [a] */
    if (D) E = b;    /* mov ecx, [b] */
    if (G) H = c;    /* mov edx, [c] */
    if (B) C = d;    /* mov eax, [d] */
    if (E) F = e;    /* mov ecx, [e] */
}
```

| construct between two probes | turns |
|---|---|
| `H = C + 5`, `H = C`, `g(C)`, `*q = 1`, `s->a = 0` (one load or one address) | 1 |
| `H = s->a`, `g(s->a)`, `*s->p = 0`, `P[c == 0]`, `H = c + d`, `*q = c` | 2 |
| `H = *s->p` | 3 |
| a call result, `fnstsw ax`, a dividend, a compare of memory with a constant, float code | 0 |
| a variable (two uses or two assignments), whatever register it gets | 0 |

Within one statement the turns follow the order VC8 evaluates the expression tree, not always the
emitted order: in `a->x < Tab[i].b` the right operand's address is allocated before the left load.

**A value loaded into its own base register** (retail `mov eax, [p+N] / movsx eax, [eax+i*4+2]`, then
`ECX`, `EDX` for the next two loads; ours `movsx ecx, [eax+...]`, `EDX`, `EAX`) is not a hint: an
indexed load never has one. Retail gave registers to the address of the load, then to the whole other
operand, then to the loaded value, and the pointer had come round to `EAX` again. Ours finishes the
load first. `AIPathSpecialRouteReaches` (`&sys->routes[path->links[i].index]`): naming the index, the
table, the element or the path system, an `i16` index local, `+` for `&[]`, a `while` loop and a reused
index variable all compile the same; the order comes from the operand sort of the addition
([Base and index order in an address (U1)](#base-and-index-order-in-an-address-u1)), not from the
allocator. Still open.

**A scratch swap** (the same instructions with `EAX`/`ECX`/`EDX` permuted from one point to the end,
often with another encoding size) means the rotation is out of step from that point. From the first
differing instruction look upward for the last value that could be either kind: it is a temporary on
one side and a variable on the other, or one side has one temporary more before that point.

- `Arcade_CoinCollected`: `Player[player_index == 0 ? 1 : 0]` is a `setcc` temporary; retail's index
  was a variable assigned in `if (player_index == 0) other = 1; else other = 0;`. Both spellings
  compile to the same `xor eax, eax / test / sete al`.
- `SetDrawGoldBrick`: `stage = packet->stage;` was loaded before a store to `DrawGoldBrick_Stage` that
  might alias it, so it stayed a variable. With the global `static` (it is used only in its unit) VC8
  knows the store cannot alias, substitutes the load, and the function is exact.
- `antinodeEditor_MainMenu`: retail `mov eax, [eax+N] / movzx eax, [eax+M]` against our
  `movzx ecx, [eax+M]` and every later register one step on: the inner pointer was a local
  (`T *q = p->q; f(q->byte >> 7)`), a variable that takes no turn.

Natural changes that move a value between the kinds or add or remove a turn:
- a ternary or boolean expression (`c ? 1 : 0`, `!x`, `a == b` as a value) is a temporary; a variable
  assigned in `if`/`else` is a variable;
- the same for a selected argument that both sides compile to `neg / sbb / and`: `f(c != 0 ? K : 0)` is a
  temporary and takes a turn, `if (c != 0) { c = K; } else { c = 0; } f(c);` is a variable. Retail then has
  the next argument in the same scratch register (`push eax / mov eax, [arg] / push eax`), the pushes
  stand before the stores instead of behind them, and every later scratch register is one step on. The
  Android form without the `else` keeps a branch here (`NewRayCast`, `NewRayCastSet`, `NewRayCastSetMask`,
  `NewRayCastMask`, all exact by this one change; `scan_flags = c ? K : 0;` as a statement does nothing);
- a virtual or uncalled function that returns nothing in our source while retail keeps a parameter in `EAX`
  to the end and gives the last temporaries `ECX` and `EDX`: it returned that parameter
  (`ThingManager::AddThing` ends in `return thing;`, like `AddThingAfterThis`);
- an expression written out at each use is one shared temporary, not a variable: against a local that holds
  it, argument loads, stack slots, x87 operand pairs and `jne` placement can all differ while the code is
  otherwise the same. When only such a detail is left, remove the local and write the expression in each
  argument (`eduiMenuRender`, `eduicbRenderExpander`, `eduicbRenderProp`, `eduicbRenderTextPick`);
- `p = p + n; use(p);` keeps `p` a variable; `use(p + n)` makes a temporary;
- reading a field twice where retail read it once into a local (or the reverse);
- a global only its own unit uses is probably `static` in retail, and loads move across its stores;
- an inlined helper brings its own temporaries, so a missing or extra inlined call shifts the
  rotation for everything after it;
- an expression written out twice (a sum in a guard and again in the call) instead of a local
  (`ShaderCompilerBufferAllocator::AppendBytes`);
- a minimum written as `x = a < limit ? a : limit;` instead of `x = limit; if (a < limit) x = a;`:
  the ternary names `a` twice, which adds a reference to every variable inside it and can break a
  priority tie. `PC_SHADER_PARAMETER_LOCAL::SetMatrixValues` went exact with `count * 4 < available ?
  count * 4 : available` (retail: `count` in `EBP`, `this` spilled to the stack);
- the position of a register argument of a `static` callee: arguments are evaluated from the last
  to the first, the register argument included, so its loads take their turns where its parameter
  stands. Retail evaluating the pushed `reflection` flag before the register `locator` means the
  parameter list is `(object, model, locator, reflection)` (`ParaphernaliaPlace`, `ParaphernaliaRemove`
  in `DrawParaphernalia`; `DrawExtraCharacterLayerBits` in `DrawCharacterAttachments`). The callee's
  code and the pushes stay the same;
- a value read into a local that is then passed and assigned again (`layers = c->layer_mask;
  layers = AdjustLayerBits(layers, o);`): the first piece is a variable that does not live across a
  call, so it takes `EAX` without a turn (`DrawParaphernalia`).
- a test chain that guards nothing leaves no code, but a value computed only for it can still take a turn.
  When every branch of the chain already leads to the same block, the last dead-store pass
  (`GdfRemoveDeadStores`) removes the tests and their values together: no turn. When an early `return` of
  an inlined helper still jumps over a later test, the pass finds nothing, `FgDoEarlyLateFlowOptsOnce`
  takes the branches away afterwards, and the value stays through register assignment. `CutScenes_Update`:
  the button mask of its skip test takes `EAX` only when `CutScene_IsSkippable` has a `return 0;` inside
  its condition as well as behind it. The helper's own copy decides between the forms: its last condition
  must join another failing path, or its tests fold as well and the copy gets shorter.
- a test of a parameter written twice in a row (`if (c) { A } else { B }` and again `if (c) { C } else { D }`)
  compiles to one branch with the arms joined, but the second compare still takes its turn where the first
  arm ends. Retail then has every scratch register of the `else` arm one step on, with no instruction
  between the arms to show for it. `FmvOpen`: the first `if (render_to_texture != 0)` sets up the target
  and the sizes, the second one the position and the scales. One `if` with both parts in each arm, a
  result variable, and a second test of the target pointer instead all lack the turn.

## Base and index order in an address (U1)

`[eax+esi+0x80]` against `[esi+eax+0x80]` with the same registers is not register allocation. VC8 puts
the two operands of an addition into a canonical order that follows the identity of the values, not
the written order: `a + n + 1`, `n + a + 1` and `&a[n + 1]` compile the same.

### The mechanism (read from c2.dll, checked on micro-tests)

An address has no rule of its own. `[a + b]` is the integer addition `a + b`, and its operands were
already sorted by the optimizer with the key of [x87 operand order](x87.md#the-key): `OptCmpHashVal`
compares the 32-bit key each expression node carries, the larger key comes first, and code generation
makes **the first operand the base and the second the index**. (`AddrModes` and `BuildAddr`, the c2
functions that could form an address another way, are never entered at `/O2`.) The sort runs before and
after the optimizer numbers its expressions; the last run that touches the sum decides. The key is
`depth << 24 | node count << 16 | hash`, so an expression that is still a tree beats every single value;
for the single values that meet in an address the hash is:

| operand | key |
|---|---|
| plain variable: a parameter, a local, a member of a local structure kept in a register, a local of an inlined helper, a strength-reduced loop offset | `0x10000 + 0x20 * symbol number` |
| a value used more than once, which the optimizer numbered (`index * size` used in two addresses, a sum) | `0x10000 + (0x40 * entry number) mod 0x10000` |
| a pointer loaded from a field (`p->array`), the address `p + offset` being entry `N` | `0x10008 + 0x4000 * (N mod 4)` |

Predicted and measured on 24 generated functions (a loaded pointer against a shared `index * 16`, with 0
to 512 dummy comparisons in front to move both numbers): all 24 right. Three rules in source terms follow.

**1. Two plain variables: the one with the higher symbol number is the base.** Symbols are numbered in
this order: parameters from the last, the function's locals, then the members of local structures in
the order the function's own text first names them (`line.data` is a symbol of its own once the
structure's fields live in registers), then, while the inlined calls are expanded, each helper's locals
and the structure members that only helpers name. So in an inlined scan `line->data[i]` over a local
`line`:

- the caller names `line.data` somewhere in its own text (before or after the call): the member is
  numbered before the helper's `i`, and `i` is the base, `[i + data]`;
- only inlined helpers touch the member: it is numbered after `i`, and the pointer is the base,
  `[data + i]`.

`ShaderCompilerParser::LoadSourceLines`: retail has `mov cl, [esi+eax]` (pointer first) in the inlined
`ShaderLineIsDirective`, ours had `[eax+esi]` because the loop body said
`text.AppendBytes(line.data, line.length)`. Retail keeps a 25-byte out-of-line helper right behind
`ShaderLineIsDirective` that nothing calls and that does exactly this append; called as
`AppendTextLine(line)` the function is exact. A swapped pair in an inlined helper is therefore a mark
of a second helper that the caller's text hides: look for an uncalled out-of-line copy next to it.

A partial initialiser names only the first member: `NUVEC4 delta = {0.0f};` in front of a loop gives `delta.x`
a low number while `delta.y` is numbered at its assignment in the loop, without code when every field is
assigned again before it is read. In `OccluderSet::IsOccludedSphere` this turns the `x` factors of the dot product and
leaves the `y` factors, but the smaller key of the `x` product then swaps the two terms of the sum (not exact).

The members of a local structure that only inlined members touch are numbered in the order of their first use in
those members. `NetworkObjectManager::Receive` needs `message.read_offset` before `message.data`: `Read8` copies
the offset into a local (`u32 offset = read_offset;`) before its test of `data`. The code of every other caller
stays the same.

Open in this rule: `NetworkObjectManager::RemoteCall`, `ObjectCall` and `ObjectOwnerCall`. The pair is
`data->bytes + read_offset` of the inlined `Prepend<T>` on the copied message. The inlined copy
constructor stores `data` first, so `read_offset` gets the higher number and is the base; the original has
`data` as the base. A member is numbered late when its address (`this + 4`) has two uses in one helper: with
`data` set through a helper that returns the reference, all pairs of the three functions turn and the exact
`ObjectOtherCall` stays exact, but the copies built on the argument stack then read `data` again. The original
also aligns behind some inlined `Prepend<u8>` calls: the trace of a loop over one element that was removed late.
The step written through a local (`offset = read_offset - bytes; read_offset = offset;`, the local in the address) also
turns both pairs of `RemoteCall`, because the local is numbered before the members, but the step becomes `add reg, -1`
for `sub reg, 1` and the out-of-line copies and `ObjectOtherCall` stop matching: the original steps the member in place.
A base class or a member class for `data` or for the two offsets keeps the order while its copy is implicit.

**2. A pointer loaded from a field against an offset.** `N` is the number the optimizer gave the
address `p + offset` of the field, counted as in [x87: where the number comes from](x87.md#the-key)
(a load through a new pointer 3, an operator or comparison 1, a bitfield test above bit 0 one more).

- Offset is a strength-reduced loop index or a variable: the loaded pointer is the base unless
  `N mod 4 == 0` (measured: zero to four dummy comparisons in front of a loop over `s->portals[i]`
  give offset, pointer, pointer, pointer, offset as the base).
- Offset is a shared `index * size` with entry number `n`: the pointer is the base when
  `0x4000 * (N mod 4) + 8 > 0x40 * n mod 0x10000`. With fewer than 128 entries in front that is again
  `N mod 4 != 0` (entry numbers start at 128, and a later pass of the optimizer continues at the next
  multiple of 32); above entry 256 the pointer needs residue 2 or 3, above 512 residue 3, above 768 it
  never wins, and at 1024 the cycle starts again.
- Offset is a shared `index * size` and the pointer is a member of a global struct at a constant address: the
  pointer is a plain global here, and the offset gets its number in a later pass, whose first number is
  rounded up to a multiple of 32 behind the first table. Statements anywhere in the function, also behind the
  pair, then move nothing until the first table crosses such a multiple, and move the offset by 32 at once.
  `DisplayListLinkDynamicMtls`: entry 0x3ed has key 0x1fb40, above every global, and the offset is the base;
  with 17 to 20 more entries in the first table it is 0x40d, the key wraps to 0x10340, and all 14 pairs turn
  to the original's order, which made the function exact.
  Statement forms that compile to the same code there and their price in entries: a helper that reads the
  global struct through a pointer local instead of by name +11, one read of a member through that pointer
  instead of by name +2, the address of a member (`&manager->dynamic_scene`) stored in place of the pointer
  local that already holds it +1; `--x; if (x == 0)` for `if (--x == 0)`, `memcpy` for a struct assignment,
  `<< 17` for `* 131072` and an `||` test for the negated `&&` test 0; a copied cursor that is then
  advanced (`cursor = base; cursor.dlist_ptr += n;`) instead of `cursor.dlist_ptr = &base.dlist_ptr[n];` at
  least +1.

`Signals_Load` is the shared `index * size` case solved from the other side: `n` has to pass 256, so the first
table must grow past the next multiple of 64. Dead `i32 probe = p->field;` locals in a scratch copy measure the
distance: 22 of them turned all six pairs. A callback's `void *` parameter with a typed local
(`WORLDINFO *world = (WORLDINFO *)world_info;`) is worth 16 there, since every use of the alias is entered again; a
`u32` index with a signed limit test (`(i32)index < world->signal_count`) covers the last six, one conversion per
subscript, and the function is exact. The unsigned index without the alias, or a call result in a local before
its store (1), is not enough.

So a swap of this kind is the same finding as a lone swapped x87 pair: the code **before** the first use
of the pointer has 1 to 3 expressions more or fewer than retail's. The same count decides other operand
orders too. `BackFlipCode`: retail loads the animation index before the model pointer in
`object->character_model->model_data_b[object->player.context_animation]`, ours the pointer first; the
index side wins when the address of `context_animation` has a residue other than 0, one more than ours.
The test in front of it reads bit 20 of the player's flag word; as a bitfield member
(`jump_press_held`, set where a jump starts, cleared when the button is released) it is one expression
more, and the function is exact. The same member in `JumpCode` and the three places that set it
compiles to the same code as the mask.

Needed and not found (each would be a statement that adds or removes expressions without changing the
emitted code): `NuPortalResetActive` (`N` = 164, retail pointer first: any other residue; its sibling
`NuPortalSetActive` has the same swap), `DrawMiniKitCount` (`N` = 283 against the shared `model * 16`
at 284, retail offset first: one or two more), `Hub_UpdateMiniKits` (residue 0, retail pointer first).

**3. A pointer and the result of a call.**

| source | address |
|---|---|
| `p += f() + 1; use(p);` | `[p + result + 1]` |
| `q = p + f() + 1; use(q);` with another local | `[result + p + 1]`, the sum in the result's register (`lea eax, [eax+edi+1]`) |
| `use(p + f() + 1)` | `[result + p + 1]`, the sum in the next scratch register (`lea ecx, [eax+edi+1]`) |

Measured, not derived from the keys: the three spellings go through the same comparisons in the trace
(the call result has the tree key of the call in one sort and key 0 in the next), and only the first,
which assigns to its own operand, comes out with the pointer first. `Action_FaceLocator`:
`name = value + NuStrLen("name") + 1; ... AIPathFindLocator(sys, name);` with a local of its own, where
the siblings that are exact with `value += ...` have the other order in retail too.

### Earlier findings, in these terms

| change | effect |
|---|---|
| two parameters | the earlier parameter is the base (rule 1: parameters are numbered from the last) |
| two locals | the one assigned later is the base |
| a loaded field or global and a parameter | the loaded value is the base (rule 2, unless the residue is 0) |
| an offset derived from a loop index, and a pointer field | with the parameter used directly the offset is the base, with a local copy of the parameter the pointer is (rule 2: the copy moves `N`) |
| a byte page index and a key into one table (round 78) | `i8 page = page_index; table[page * 0x100 + key]` (the unit's own `PollKeyboard` form) puts the page in the base; a pre-shifted `i32 page = page_index << 8` puts the key there (`PcKeyboardReadKey`) |

**The order also depends on how many values the function created before the address** (measured on the
spill-slot and register-only class, 2026-12-04): this is `N` of rule 2, and every *used* local variable
before the address takes a number. One variable more or less before the
address flips base and index of every such address after it; an unused declaration changes nothing
(control on `pathEditor_Enter`). So for a base and index swap that the rules do not explain, count
variables, do not rewrite the address:

- **Which loops share an index variable.** A loop that reuses the function's `index` against a loop with
  an index of its own (`for (i32 extra = 0; ...)`) is one variable of difference. Exact this way:
  `NuMusic::GetTrackHandle` (the extra-track loop has its own index), `CutSceneSwapStreamAsset` (the
  locator loop has its own, the other three share one), `fun_00602a90` (the morph-target loop has its
  own). Try each loop on its own: in `CutSceneSwapStreamAsset` the third loop alone, or all four, on
  their own index fix the addresses and permute two spill slots instead; only the first loop is exact. `pathEditor_Enter` gets its three route addresses right
  with one of the three list loops on its own index (one inlined `strcpy` pair stays open: retail has
  `[difference + source]`, as every micro-test of the intrinsic gives, ours the reverse in this one place).
- **A local alias of a global.** `GIZMOTYPES *types = gizmotypes;` or `world = WORLD;` followed by uses
  of the alias is one variable more than reading the global at each use. VC8 loads the global once
  either way when nothing is stored in between, so the code is the same except for the address order.
  Exact with the alias removed: `GizmoFindByData`, `Action_AddScriptProcessor`.
- A copy of a parameter that is propagated away (`NUGSCN *gscn = scene;` used in place of `scene`) is
  not a variable and changes nothing (`NuPortalResetActive`).

The last row of the table depends on field offsets, so treat it as two spellings to try. Exact this way:
`GizAction_SetAIMessage` (`argument += NuStrLen("Val") + 1; value = NuAToF(argument);`),
`SecurityDoors_AddGizmos` (the world parameter copied into a local, as its exact siblings do),
`NuTexAnimProgRead` (a bump allocation from a `VARIPTR`: the buffer aligned in place, the pointer read
back, then the buffer advanced with `+=`, not a local pointer plus a size written back).

## Constants in registers (U8)

A constant used often enough becomes a variable ([Variables: priority, then a fixed register order](#variables-priority-then-a-fixed-register-order)): it holds a register from its first use to
its last. VC8 also knows what every register holds at the end and uses it: an immediate equal to a
known register value becomes that register (`push eax` for `push 0` after `test eax, eax / jne`), and a
constant close to one is built from it (`lea eax, [ecx+2]` for `return 1` while `ECX` is -1).

`c2trace.py registers` shows a constant's candidates by value (`const 0`, one per piece after a
split) with the benefit of each use: +1 where the instruction has a memory operand the register can
replace, 0 where an immediate does as well, minus the block weight for the load. Only a benefit above
0 gets a register. A constant in a register that the table of held constants does not list is a
variable or temporary known to hold that value, or a scratch value that went to `ESI`, `EDI`, `EBX` or
`EBP` because `EAX`, `ECX` and `EDX` were taken (`--scratch`).

So a U8 difference is a lifetime or use-count difference:

1. **Statement order.** `NuRndrBeginScene` has `or ecx, -1` at its top and returns with
   `lea eax, [ecx+2]`: the first `= -1` assignment came first in the source (the struct's first member)
   although VC8 emitted its store later, next to the other -1 store. With both -1 stores at the end the
   return is `mov eax, 1`. Init functions written in the emitted store order are wrong for the same
   reason: VC8 groups stores of one constant, so two constants held in registers at once
   (`mov esi, 0xa` .. `mov eax, 8`) mean the members were assigned in declaration order
   (`PC_WINDOW_OPTIONS::Defaults`).
2. **Use count.** A constant gets a register at about five source uses, counted **before** identical
   arms are merged. One `mov [g], reg` in retail can stand for several `g = 1` in arms or a
   `?:` chain, where `g = A || B || C;` has one (`MenuUpdateCustomiser`).
3. **Same value.** -1 constants share a register only when they are the same value, so every field
   involved is signed: one `u8`/`u16` field turns its constant into 0xff/0xffff, and the count drops
   (`InitCreature`: `object->player_index = -1`, the `i8` member, not `player_slot`).
   The same holds for a mask: a constant is a candidate by its value, whatever the width of the
   instruction, and a byte constant needs two uses in the function to be one. `CutScene_Configure`
   clears two flag bits of a byte (`and byte ptr [eax+18Ah], 0FCh`) and later aligns a pointer
   (`and eax, 0FFFFFFFCh`). With the flag byte signed (`i8`, `&= ~3`) both are the value -4, one
   candidate with a use in the block of the default stores, and that one candidate more there
   (the pressure) lifts the -1 of the same block over the loop cursor it tied with. With a `u8`
   member the mask is 252, used once, and no candidate. So a constant that loses a tie by one
   candidate in its block: look for a byte mask or value there that equals a wider constant
   elsewhere in the function once it is sign-extended.
4. **A register that survives a call** ([Registers that survive a call, and the empty hooks](calls-and-hooks.md)). `fun_005fe910` holds zero in `ECX` across two calls
   to an empty hook of its unit.
5. **A zero from `memset`.** A run of adjacent clears from `xor eax, eax`, with later `= 0` stores
   reusing that register, is a small `memset` (I75).
6. **Switch on the member, not the parameter** (round 78). `SoundQueue::SoundQueue` stores
   `format_mode = mode` and switches on `format_mode`: with the switch on `mode` the constant 1 of the
   case arms never got `EDI`. Its file-local counter is `static` (kept across the stores through
   `this`, so `serial = PCSoundStreamSerial++` loads once and adds `EDI`), and
   `count = read_index = write_index = 0` gives retail's reversed store order.

A constant in a register blocks that register only where one of its uses can still be reached.
`StartBlock` (open): zero is in `EAX`; the last branch stores no zero, so its pointer takes `EAX`
in ours, while retail has it in `ECX`. One more zero store at the end of that branch gives retail's
registers (traced: the pointer's allowed set then lacks `EAX`), so in the original a use of zero was
still reachable from that branch when registers were chosen. Moving the existing zero and constant
stores behind the `if` chain is not it.

A value tested for zero and still in a register on the fall-through is known to be zero there (`push
eax` for a literal `0`). That needs the tested value in a register, which a global read once for the
test never is; only a local copy read before the test reproduced it.

### A field compared with two constants is read twice, unless a cast is in the way

`p->x < 4` and then `p->x == 3` give two `cmp [mem], K`: VC8 does not share a plain field read that is
compared with a constant, for signed and unsigned fields of every width. A sign cast on the compared
field (`(u32)p->x < 4` on an `i32` field) makes the read a value of its own, and every later read joins it
(`mov eax, [mem] / cmp eax, 4 .. cmp eax, 3`). So retail reading a field again at each compare, where ours
keeps it in a register, says that the field has the other signedness and the cast in our source is wrong
(`ThingManager::cbEdTimingSelect`, exact with `eduiitem_s.data` as `u32`).

A compare of a field and a conversion of the same field to `f64` behind it do share one read. Two `[mem]`
operands there mean the second use goes through another address expression, a pointer local to the field
(`spread` in `GizTurrets_Update`, exact).

### How a constant gets a register (read from c2.dll, traced)

The steps inside `Globregs`, in order:

1. `CmdIdentifyImmedCandidates` turns the immediate operands of one value into uses of one constant
   symbol where `CmdCanEnregImmed` allows it. The signed and the unsigned 1 are the same symbol. A zero
   moved into a variable that is itself in a register is not a use.
2. The constant is then a variable like any other: it gets lifetimes, and each lifetime is cut into
   pieces without a call inside. A piece with one reference is dropped (`SpillObvious`): the immediate
   stays.
3. `Spillcosts` gives each piece a benefit. A use counts 1 times the block weight when the other
   operand is memory (a store to memory, `cmp`/`test`/`add` of a memory operand) and 0 when it is a
   register (`mov eax, K` for a return, a compare of a register). The load counts minus 1 times the
   block weight. A store into a local counts 0 while the local is a register candidate and 1 once the
   local is spilled.
4. `Color` gives a register to a piece with a benefit above 0. A piece at 0 goes to `SpillOrDefer`,
   and `RestrictToReg` saves it when it has a preferred physical register that is free over the whole
   piece: the piece is restricted to that register and coloured. A return value prefers `EAX`.
   The profile-guided filter `GrgSpillCheapSyms` is not run in this build.

So one store of a constant to memory plus a return of the same constant is a piece with benefit 0 that
gets `EAX` if `EAX` is free from the store to the return: `mov eax, 1 / mov [g], eax / ... / ret`
with no second `mov eax, 1`. This is what the script actions with one `if (first_time == 0) return 1;`
guard show (15 exact ones). A guard that keeps a value in `EAX` (`sys == NULL || first_time == 0`
with the system pointer just loaded) blocks the register and both constants stay immediates.

**Source rule: a result variable returned once.** Retail loads the initial value of a result into a
callee-saved register at the top (`mov ebx, 1 / mov [slot], ebx`, or a zero register), a path that
gives up returns that register (`mov eax, ebx`), and another path returns a literal
(`xor eax, eax`). That is one `return result;` at the end, behind nested guards, with every arm
assigning the result (`available = 0;`), not an early `return K;` in the arms: the copies VC8 makes of
the one return block ([Return blocks](control-flow.md#return-blocks)) read the variable, and on the
paths that never assigned it the variable still is the constant's piece. Early `return K;`
statements give each path its own literal and the constant no register. Exact this way:
`NetworkObjectManager::SendPushMessage` (`i32 available = 1;`, both the single-peer and the
all-peers arm clear it, one `return available;`), `KnotHelper::CreateObject` (`SplineKnot *knot =
NULL;` before the guards, `if (spline != NULL) { knot = new SplineKnot; ... } return knot;`).

### Where a split constant loses its register (read from c2.dll, traced)

When a variable takes the last register that a group of candidates could have had, the candidates are cut
along **regions**, not at their own uses. A region is a run of neighbouring blocks that still have one free
register in common. Each block, in layout order, joins the region of the first neighbour for which that
holds: predecessors first, in the order of the block's predecessor list (the newest edge first), then
successors. At a block whose predecessors lie partly in its own region and partly in others, the candidate
is cut at the **end of every predecessor from another region**. That cut also hits the predecessor's other
successor: a constant that lives on there is loaded again or becomes an immediate.

So a constant that ends one block too early (retail `cmp ebp, esi` and `push esi`, ours `test ebp, ebp` and
`push 0`) can depend on code far below: on which exit reaches the shared end block first in that list. In
`ForcePushCode` the block before the two calls also jumps to the end of the function. With a flag
(`complete = a; if (!complete && b) { complete = c; } if (complete)`) the exits behind the flag made two
exit blocks, and the newer one put the end block into the wrong region. Written as one condition,
`if (a || (b && c))`, there is one exit block, the end block joins the region of the entry, and the function
is exact. The instructions of the condition itself are the same in both forms.

The order of that predecessor list, as traced: direct jumps first, the last one in code order in front; then
jumps that VC8 threaded through a later test; the fall-through edge last. A flag can therefore also be what is
missing. `CodeMenu`: ours kept -1 in one register over the slide part, the `else` arm and the exit block, the
original loads it only in the exit block. The failure arm of the code entry jumped straight to the slide test,
so that edge came first and tied the test to the region of the code entry. With a flag set in both arms
(`accepted = 0;` / `accepted = 1;`) and tested once behind them for the two statements of the success path, the
jump is a threaded one, the edge of `if (confirm)` comes first, the constant is cut on both sides of the slide
test, and the function is exact. The flag leaves no instruction.

`NuDatOpenEx` is the same with a variable: retail loads `mode` into `BX` at the entry, ours used it from memory
there and loaded `BX` behind the `file != 0` test. The shared exit had the failure block as its newest edge,
joined that region, and `mode` was cut at the end of the entry block. An `else` arm on the first test
(`} else { header = NULL; }`, then one `return header;` below) sends the jump of the entry block to the exit
later, when the arm folds away. That makes it the newest edge, and the function is exact. An exit of its own
(`if (file == 0) { ...; return NULL; }`) also loads `BX` at the entry but leaves two exits.

**The arm an override test names first decides the edge order too.** `MoveGameCamera`: retail keeps 1 in `EDI` over a loop
and a `cmp [count], edi` behind a call after it; ours had the loop alone in `ESI` and compared with an immediate. Three
seeks stand in front, each `if (override != -1) { field = override; } else { field = Seek(...); }`; ours had the middle one
as `if (override == -1) { seek } else { store }`. Both spellings give the same instructions for the seeks, since the store arm
is merged into the tail of the seek, but the region that reaches the loop is another one. Written like its two neighbours
the function has the original's piece. So when a constant is cut one block early, also try the other polarity of the
`if`/`else` pairs in front of it, most of all one that is written unlike its neighbours.

**One constant can move the start of another.** Constants that fail for want of a register in the same retry
are cut over the same regions. In `ZipUp_MoveCode` (open) zero is loaded in front of a `cmp byte ptr [m], bl`
where retail compares with an immediate and loads zero one block later: the `0x4000` of the function and the
`0x4000` of an inlined helper form one candidate, and it is cut together with zero. With another value in
one of the two places zero starts in retail's block. So look at every constant that is split in the same pass,
not only at the uses of the misplaced one.

**The order of several loads in one reload block** (`fldz` against `fld1` first, `fld [size]` before or after them)
is the ascending candidate number of the pieces. The pieces are numbered in the order of the candidates they were cut
from (function-scope locals, globals, block-scope locals, temporaries, constants), but each takes a number from the
list of freed candidates first, last freed first, and a new number only when that list is empty. Freed before the
first cut are the temporaries that were folded into their one use. `Hub_DrawFreePlaySelect` has five of them, the first
five pieces use them up, and the loop-top loads come as size, dy, 0.0f, 1.0f; the original has 0.0f first. A
longer list would allow that (not reproduced; open). Moving the constant in the source does not change this order,
and naming a value once more (`selected`, `item`) adds no entry.

### Two reloads at the end of a loop change places (read from c2.dll, traced)

Several values that were split around a loop are loaded again on its back edge. Two of those loads, or the
stack slots behind them, can stand in the other order. The loads follow the **ascending candidate number** of
the split pieces, and their slots follow the loads. A piece does not get a new number: it takes the number of
a candidate that was removed before, the last one removed first. Two passes remove candidates:

- copies that become one with their source, such as the pointer parameters of inlined helpers. The copy that
  stands first in the code is removed last, so it is reused first;
- after that, addresses `[reg + k]` that are cheaper inside the instruction. These are reused before the copies.

So the order depends on how many inlined pointer arguments and folded addresses the whole function has, not on
the two values. In `PostBlur7x7Low` (open) five split constants take the numbers of five folded addresses, and the
width and the height then take those of the `tuple` copies of the first two sampler tests. The original has
height before width. Naming the width in the loop, or reading the helper's values first, does not move them. The
number order of the `tuple` copies follows their symbol numbers, and plain inlined functions release those last in,
first out, so the first copy always gets the lower one. One more copied address in front of the first test, numbered
above it (a pointer local behind three parameters of an inlined setter), does turn width and height, but the setter's
stores then no longer merge.

### Zero in a register: three sources, and what decides (round 81)

A zero in a register comes from one of three places, and retail shows which:

| retail | what holds the zero |
|---|---|
| every use inside a stretch takes the register, compares of registers and pushes included (`cmp eax, ecx`, `push ecx`, never `test eax, eax`) | a constant candidate that `Color` gave a register (the steps above) |
| memory operands take the register (`mov [m], esi`, `cmp [g], esi`), compares of registers stay `test`, a return is `lea eax, [esi+K]` | a variable that is zero at that point (`i32 i = 0;` at the top); the late pass that knows what every register holds replaces the immediate, it never makes a `cmp reg, reg` |
| `xor eax, eax` directly in front of a run of adjacent stores, although another register is already zero | a `memset` (it brought its own `xor` in `PodSprint_InitAISpline`, where `EBP` was zero already) |

Measured on small tests (`/tmp/claude-0/wt1-scripts/r81/m/a1.c`) and with the benefit trace (`KTBEN=1`):

- `cmp [mem], 0` counted **0** in every trace of this round (the global or parameter compared is a
  candidate or a one-use load itself at that time): three tests of globals against zero stay
  immediates. Stores (`mov [mem], 0`, byte stores too) count 1. So a candidate needs two zero stores,
  or one store and a free preferred register.
- A store counts only while the destination is memory. A global that is promoted to a register over a
  loop is not memory there: `g = 0;` in front of the loop is then the start value of that register
  (`xor eax, eax / mov [g], eax`), not a use of the constant.
- `v = 0;` on a register variable is not a use, but it is a preference: the piece of the constant that
  **ends** at that statement is allowed the variable's register and nothing else
  (`allowed=EBP preference 6:-1` in the trace) and then shares it with the variable, with no second
  `xor`. A piece that would reach across the variable's lifetime cannot have that register and is cut.

**Source rule 1: zero stores stand in front of the `v = 0;` whose register they use.** Retail zeroes a
callee-saved register at the entry, compares globals with it there (`cmp [g], ebp`), stores it into
a run of locals or members further down (`mov [esp+N], ebp` four times), and the same register is
then a counter that starts at zero; `test eax, eax` and `push 0` right behind the run are not
replaced (they lie behind the assignment, outside the piece). That is `lines[0] = NULL; ... lines[3] = NULL; paragraph_count = 0;`: one piece from the
first test to the last clear (9 uses, benefit 3), ended by the assignment. With `paragraph_count = 0;`
written first the variable owns `EBP` over the clears, the piece is cut, the entry tests stay
immediates and the clears get a scratch register of their own (`xor ecx, ecx`, 6 uses, benefit 3) that
also takes the compare and the push behind them (`cmp eax, ecx`, `push ecx`). A `for` loop over the
array instead of four statements changes nothing; a chained assignment does (`TextCrawl_Draw`: the
register part is retail's with the reordered statements; its last `else` arm is still laid out in
another place: retail has it between the vehicle arm and the character arm of the bonus test, ours
behind the whole episode arm; not found).

**Source rule 2: a zero that ours keeps in a register and retail does not have.** Ours zeroes `EBX` at
the entry and uses it for byte and dword operands all the way down (`cmp byte [esi+N], bl`,
`mov [g], ebx`); retail has immediates and, where ours stores the register into a global, `xor eax,
eax / mov [g], eax` in front of a loop that builds a value in `EAX`, with the second store of the
global **inside** the loop guard (`jle skip / loop / mov [g], eax / skip:`). The global was updated in
place, `mbuttons = 0; for (...) { if (...) mbuttons |= 1u << button; }`, not through a local mask
stored afterwards: the store of zero then belongs to the promoted global, the constant keeps one
store (benefit 0) and stays an immediate. The single store behind the loop needs the global to be file
`static` (an extern one keeps its store inside the `if` in the loop); its neighbour
`PcMousePressedMask` already was (`PC_INPUT_RUNTIME::UpdateMouse`, exact). The same function showed
two things that are not about constants: where retail stores a register that still holds the value
just written to another member (`mov [current], cx` ... `mov [previous], cx`) the copies were written
per element (`previous[0] = current[0]; previous[1] = ...`) and not as a `for` loop, because an
unrolled loop reloads the member; and with every element written out the address entries of the
members are created at the first statement, which moved two operand pairs
([Base and index order](#base-and-index-order-in-an-address-u1)). `change -= 65536.0;` in place of
`change = (f32)(change - 65536.0);` reversed the last x87 pair there.

A header that loses an `extern` this way shifts the symbol numbers of every unit that includes it
(`BoulderSpawn` flipped); declaring the accessor that had no prototype (`NuMouseButtonDown`) in the
same place keeps the count.

Scanner: `/tmp/claude-0/wt1-scripts/r81/zscan.py` lists functions where the two sides disagree on
`mov/cmp [m], 0` (107 rows; most are other kinds of difference), `dd.py <name>` shows one.

Open zero cases, with what the trace says:

- `PodSprint_InitAISpline`: retail's zero is a coloured constant in `EBP` from the entry (`cmp ecx,
  ebp` for the three parameters and the call result) that becomes the loop index. In ours the piece has
  benefit -1: its one store, the start value of the strength-reduced offset, goes to a register
  (`EDI`), where retail has it in memory (`mov [esp+0xc], ebp`) and uses `EDI` only as a scratch
  register for an argument. Retail also tests `count & 1` before it builds the point address and
  pushes the two `NULL` arguments before the line is chosen. Not found: ternary, `if`/`else`, either
  statement order, `for (i = 0; ...)`.
- `KillPartsByScene`: retail zeroes `ECX` inside the block of the four clears and tests the member with
  an immediate; ours keeps the zero over the whole loop. `memset` of the three-pointer struct, indexed
  forms and other statement orders do not give it.
- `GizTurrets_Reset`: retail has `EAX` zero for the two pointer clears only, the byte clear between
  them is an immediate; in ours the byte store is a use of the same constant (benefit 2, `EBX` only)
  and nothing is coloured.
- `Batarang_FindTarget`, `Action_SetOpponent`: both sides hold the zero, in different callee-saved
  registers (priority order of two variables, not a constant question).

Open, with what is known:

- `Action_SnapToLocator`: retail has `mov [check_terrain], 1` as an immediate and one shared
  `mov eax, 1`; ours holds 1 in `EAX` from the entry. Traced: the form of the returns, the type of the
  flag, a second guard and a shared return block do not change it; `EAX` held by something else through
  the entry block does (with the system pointer tested in the first guard the entry is retail's,
  instruction for instruction). It is the only action with one guard and a `/GS` cookie; what holds
  `EAX` in the original is not found.
- `Episode_CountOpenAreas`: retail loads 1 a third time at the join behind the story-or-freeplay arm;
  the pieces of the constant are cut differently, which follows from which of the globals are in
  registers there.
- `Episodes_ConfigureList` is not a constant difference: the step-14 index of the prior episodes
  starts at 0 in retail with the offset 4 of the area ids in the address, and at 2 in ours with the
  offset folded into the index. Pointer forms of the inner loop do not change it.
- `PCGraphicsFrameRenderTexture`: the quotient of the pointer difference is in `EAX` in retail and in
  `ECX` in ours. Traced: in ours the dividend is a variable (`ECX`, `EAX` excluded by the multiplier)
  and the quotient the next temporary in the rotation (`ECX`). A signed test `index < 0 || index > 15`
  makes the index a variable that gets `EAX` but lays the two returns out the other way round; the
  existing `ContainsRecord` member, an explicit division and a `u32` index give ours.
- `NuTexDestroy`: retail copies the texture into `ESI` for the reference drop (`mov esi, eax / test
  esi, esi`); the inlined `NuTexRemoveReference` has a variable of its own there. Reordered arms, an
  early return, a local and `NuTextureGetDimensions` at the destroy call do not give it. Traced: in
  ours the CSE temporary of `NuTextureDimensions[id - 1]` takes all seven references and the helper's
  local is copy-propagated away (no candidate); retail keeps it as a variable of its own (and a third
  one for the `NuTexDestroyPS` argument in `NuGScnRemove`). Fourteen more spellings of the three
  helpers and of the caller (result locals, direct table reads, ternaries, a count local) change
  nothing; an `index = texture_id - 1` local only moves the table base to `ECX` as in retail.
- `LevelObjects_InitForGame`: retail subtracts the two ranges in the registers of the globals
  (`sub esi, edi / sub edx, ebx / cmp edx, esi`); ours copies both into scratch registers first.
  No locals, initialised locals and either order of the two subtractions do not give it.
