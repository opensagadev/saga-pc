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
  integer constant and global or function address the function uses more than once ([Constants in registers (U8)](#constants-in-registers-u8)).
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

**Register choice** (`ChoosePhysReg`) is the fixed order with one refinement: preference weights for a
register that would save a copy to or from an already placed variable or a fixed register, the
strictly best one winning.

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
- `p = p + n; use(p);` keeps `p` a variable; `use(p + n)` makes a temporary;
- reading a field twice where retail read it once into a local (or the reverse);
- a global only its own unit uses is probably `static` in retail, and loads move across its stores;
- an inlined helper brings its own temporaries, so a missing or extra inlined call shifts the
  rotation for everything after it;
- an expression written out twice (a sum in a guard and again in the call) instead of a local
  (`ShaderCompilerBufferAllocator::AppendBytes`).

## Base and index order in an address (U1)

`[eax+esi+0x80]` against `[esi+eax+0x80]` with the same registers is not register allocation. VC8 puts
the two operands of an addition into a canonical order that follows the identity of the values, not
the written order: `a + n + 1`, `n + a + 1` and `&a[n + 1]` compile the same.

| change | effect |
|---|---|
| two parameters | the earlier parameter is the base |
| two locals | the one assigned later is the base |
| a loaded field or global and a parameter | the loaded value is the base |
| `use(p + f() + 1)` | `[result + p + 1]` |
| `p += f() + 1; use(p);` | `[p + result + 1]` |
| an offset derived from a loop index, and a pointer field | with the parameter used directly the offset is the base, with a local copy of the parameter the pointer is |

**The order also depends on how many values the function created before the address** (measured on the
spill-slot and register-only class, 2026-12-04). The key of a loaded pointer field is the pool number of
its temporary, with the period of 4 that [x87 operand order](x87.md#operand-order-u9-i25) rule 3 has, and
every *used* local variable before the address takes a number. One variable more or less before the
address flips base and index of every such address after it; an unused declaration changes nothing
(control on `pathEditor_Enter`). So for a base and index swap that the table does not explain, count
variables, do not rewrite the address:

- **Which loops share an index variable.** A loop that reuses the function's `index` against a loop with
  an index of its own (`for (i32 extra = 0; ...)`) is one variable of difference. Exact this way:
  `NuMusic::GetTrackHandle` (the extra-track loop has its own index), `CutSceneSwapStreamAsset` (the
  locator loop has its own, the other three share one), `fun_00602a90` (the morph-target loop has its
  own). Try each loop on its own: in `CutSceneSwapStreamAsset` the third loop alone, or all four, on
  their own index fix the addresses and permute two spill slots instead; only the first loop is exact. `pathEditor_Enter` gets its three route addresses right
  with one of the three list loops on its own index (one inlined `strcpy` pair stays open).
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
4. **A register that survives a call** ([Registers that survive a call, and the empty hooks](calls-and-hooks.md)). `fun_005fe910` holds zero in `ECX` across two calls
   to an empty hook of its unit.
5. **A zero from `memset`.** A run of adjacent clears from `xor eax, eax`, with later `= 0` stores
   reusing that register, is a small `memset` (I75).

A value tested for zero and still in a register on the fall-through is known to be zero there (`push
eax` for a literal `0`). That needs the tested value in a register, which a global read once for the
test never is; only a local copy read before the test reproduced it.
