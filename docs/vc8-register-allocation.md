# How VC8 picks registers

What decides which register a value gets, and a few neighbouring code generation choices
(sections 7 to 11), in Visual C++ 2005 SP1 (`c2.dll` 14.00.50727.762) with the
project flags (`/O2 /Gy /GS /MT`), and which ordinary source differences move it. Everything here was
measured with the real compiler on small test functions, one property varied at a time, and then
checked against functions that differed from retail only in registers. There is no compiler switch
that prints these decisions; the rules below are the model that the measurements fit.

The short version: a register difference is rarely arbitrary. It says that one value in our source has
a different **use count**, a different **lifetime**, or a different **kind** (named variable or
temporary) than the same value in the retail source, usually a few instructions *before* the first
differing instruction.

## 1. Two kinds of values

VC8 treats a value in one of two ways, and the difference matters more than anything else.

| kind | what it is | how it gets a register |
|---|---|---|
| variable | a value with two or more uses, or two or more assignments, after copy propagation: locals, reused parameters, common subexpressions, a pointer loaded once and used twice | by priority, first free register in a fixed order (section 2) |
| temporary | a value assigned once and used once: a field loaded for one store, a parameter loaded for one use, the address in `*p->q = 0`, a `setcc` result used as an index | the next register in a rotation (section 3) |

A local that is assigned once and used once is a temporary: VC8 substitutes it into its use, so naming
an intermediate value changes nothing. The exception is a value the compiler may not move: a field
loaded into a local *before* a store that might alias it stays a variable (section 5, `SetDrawGoldBrick`).

## 2. Variables: priority, then a fixed register order

Variables are allocated one at a time, highest priority first. Each takes the first register in its
order that no interfering, already placed variable holds.

- A variable that is live across a call: `ESI`, `EDI`, `EBX`, `EBP`.
- A variable that is not live across a call: `EAX`, `ECX`, `EDX`, then `ESI`, `EDI`, `EBX`, `EBP`.
- A variable that needs a byte register (a `char` stored from it, a `setcc`) cannot use `ESI`/`EDI`;
  across calls it goes to `EBX`.
- The value a function returns prefers `EAX`. A shift count is forced into `ECX`, a dividend into
  `EAX`/`EDX`, a block copy into `ESI`/`EDI`/`ECX`. `EBP` is not available in a function whose frame
  is aligned (`and esp, -8`), where it is the frame pointer.

**Priority** is the number of references (assignments plus uses), weighted by loop depth. Measured
weights, against straight-line uses counted as 1:

| where the use is | weight |
|---|---|
| straight-line code, or inside an `if`/`else`/`switch` arm | 1 (a conditional use counts in full) |
| in a loop | 4 per use, plus 2 once for the loop |
| in a loop nested in a loop | 12 per use, plus 6 |
| three loops deep | 16 per use, plus 8 |
| live through a loop without being used in it | 0 |

**Ties** go to the variable that appears first in the code, not the one declared first. The order of
declarations without initialisers has no effect at all (tested on micro-tests and on `GizBuildItMul`);
the order of *initialised* declarations matters only because it is the order of the assignments
(I2, I43).

**Interference** is what makes two variables need different registers: one is assigned while the other
still has a later use. The instruction order does not show this reliably, because VC8 reorders
independent loads; the register assignment does. Two values that share a register in retail did not
overlap in the retail source, and two values in different registers did.

Parameters start in their stack slot and cost nothing there. A parameter used once is loaded as a
temporary where it is used; one used several times becomes a variable from its first use. A local
copy of a parameter (`WORLDINFO *world = world_ptr;`) is the same variable for the allocator, but it is
a different operand for address ordering (section 4).

### What a callee-saved swap means

`ESI` and `EDI` swapped between two variables means their priorities are the other way round in
retail, or one of them interferes with a third value in retail and not in ours. Count the references
of both in our source, with loop weights, and look for the statement order that changes the overlap.
`GizBuildItMul`: retail has the player pointer in `EDI` and `amount` in `ESI`. `amount` has more
references, so it takes `ESI` in both builds; the player pointer could share `ESI` in ours because its
last use came before `amount` was assigned. Reading `amount` first and the build-it pointer second
makes them overlap, and the function is exact:

```c
amount = player->player.big_jump_animation;
buildit = player->player.buildit;
completed = buildit->built_object_count - amount;
```

The emitted loads are in the same order as before; only the registers moved.

### Static functions

A static function that takes its arguments in registers gets them from the same rules applied inside
the callee: the parameters are variables there. With equal counts the last parameter gets
`EAX`, the one before it `ECX`, then `EDX`; a returned struct's hidden pointer prefers `EAX` because
the function returns it. `void f(V *out, const V *a, const V *b)` receives `a` in `ECX`, `b` in `EAX`
and `out` in `EDX`; `V f(const V &a, const V &b)` receives `a` in `EDX`, `b` in `ECX` and the result
pointer in `EAX`. So the registers of a static helper show its parameter list and whether it returns
by value (I55, U5).

## 3. Temporaries: the rotation `EAX`, `ECX`, `EDX`

Temporaries are handed out in one pass over the function in the order the code is laid out, after the
variables are placed. Each new temporary takes the register *after* the one the previous temporary
got, in the cycle `EAX`, `ECX`, `EDX`, skipping registers that are busy at that point. The rotation
does not restart at a call, a branch or a block boundary; it runs through the whole function.

```c
void f(int a, int b, int c, int d, int e) {
    if (A) B = a;    /* mov eax, [a] */
    if (D) E = b;    /* mov ecx, [b] */
    if (G) H = c;    /* mov edx, [c] */
    if (B) C = d;    /* mov eax, [d] */
    if (E) F = e;    /* mov ecx, [e] */
}
```

What takes a turn and what does not:

| construct between two probes | turns |
|---|---|
| `H = C + 5`, `H = C`, `g(C)`, `*q = 1`, `s->a = 0` (one load or one address) | 1 |
| `H = s->a`, `g(s->a)`, `*s->p = 0`, `P[c == 0]`, `H = c + d`, `*q = c` | 2 |
| `H = *s->p` | 3 |
| a call result, `fnstsw ax`, a dividend, a compare of memory with a constant, float code | 0 |
| a variable (two uses or two assignments), whatever register it gets | 0 |

Within one statement the turns are taken in the order VC8 evaluates the expression tree, which is not
always the order of the emitted instructions: in `a->x < Tab[i].b` the address of the right operand is
allocated before the left load.

When `EAX`, `ECX` and `EDX` are all busy a temporary takes a free callee-saved register.

### What a scratch swap means

This is the common case: the same instructions with `EAX`/`ECX`/`EDX` permuted from some point to the
end of the function, often with a different encoding size. The rotation is out of step by one from
that point. Go to the **first** differing instruction and look upward for the last value that has the
same register on both sides but could be either kind. Either

- it is a temporary in ours and a variable in retail (ours takes a turn that retail does not), or the
  reverse, or
- our source has one temporary more or fewer than retail before that point.

`Arcade_CoinCollected` differed only in its last block (`mov ecx/edx` for retail's `mov eax/ecx`).
The value before it was `Player[player_index == 0 ? 1 : 0]`: a `setcc` temporary in ours. Retail's
did not take a turn, so it was a variable with two assignments, and the function is exact with

```c
if (player_index == 0) {
    other = 1;
} else {
    other = 0;
}
object = Player[other];
```

Both spellings compile to the same `xor eax, eax / test / sete al`.

`SetDrawGoldBrick` was the reverse: `stage = packet->stage;` was loaded before a store to
`DrawGoldBrick_Stage`, which might alias it, so the local stayed a variable and took no turn. In
retail it was a temporary. The global is used only in its own unit; declared `static`, VC8 knows the
store cannot alias, substitutes the load, and the function is exact (I32 is the same cause seen from
the scheduling side).

Natural changes that move a value between the two kinds, or add or remove a turn:

- a ternary or boolean expression (`c ? 1 : 0`, `!x`, `a == b` as a value) is a temporary; a variable
  assigned in `if`/`else` is a variable;
- `p = p + n; use(p);` keeps `p` a variable with one more assignment; `use(p + n)` makes a temporary;
- reading a field twice where retail read it once into a local (or the reverse) changes a temporary
  into a variable, and often removes one load turn;
- a global only its own unit uses is probably `static` in retail, and loads move across its stores;
- a helper compiled inline brings its own temporaries: a missing or extra inlined call shifts the
  rotation for everything after it.

## 4. Base and index order in an address (U1)

`[eax+esi+0x80]` against `[esi+eax+0x80]` with the same registers is not register allocation. VC8 puts
the two operands of an addition into a canonical order before it forms the address, and that order
follows the identity of the two values, not the order they are written in: `a + n + 1`, `n + a + 1`
and `&a[n + 1]` all compile the same. What changed the order in the tests:

| change | effect |
|---|---|
| two parameters | the earlier parameter is the base, whatever the expression order |
| two locals | the one assigned later is the base |
| a loaded field or global and a parameter | the loaded value is the base |
| `use(p + f() + 1)` | `[result + p + 1]`, result register chosen by rotation |
| `p += f() + 1; use(p);` | `[p + result + 1]`, result in place |
| an offset the compiler derived from a loop index, and a pointer field | depends on the pointer's root: with the parameter used directly the offset is the base, with a local copy of the parameter (`W *w = (W *)world_ptr;`) the pointer is, for the same struct layout |

The last row is not stable across struct layouts (the field offsets enter the ordering), so treat it
as two spellings to try rather than a rule. Two functions closed this way: `GizAction_SetAIMessage`
(`argument += NuStrLen("Val") + 1; value = NuAToF(argument);`), `SecurityDoors_AddGizmos` (the
world parameter copied into a local, as its exact siblings such as `Blowup_AddGizmos` already do).

## 5. Why unrelated header changes flip a few functions

`BoulderSpawn` and the other functions of docs/fragile-flips.md have two variables of equal priority
competing for the last free register (in `BoulderSpawn` only `EBX` is left: the frame is aligned and
a struct copy takes `ESI`/`EDI`; the candidates are `index` and `animation`). Adding up to 1,000 dummy
typedefs, prototypes, structs or members directly in front of the function did not flip it, so the
tie is not broken by the number of declarations as such; it follows something about the symbols and
types the function itself uses, which a header edit can reorder. The reliable cure is to remove the
tie: find the retail use count of one of the two variables (one more or one fewer natural use), not
to tune headers.

## 6. Working method

1. `python3 tools/whyline.py <function>` and read the **first** spot only. Later spots are usually the
   same shift carried forward.
2. Classify the swap:
   - `EAX`/`ECX`/`EDX` among themselves: rotation out of step (section 3).
   - `ESI`/`EDI`/`EBX`/`EBP` among themselves: priority or interference (section 2).
   - scratch against callee-saved: a variable is live across a call in one build and not in the
     other, or all three scratch registers were busy in one of them.
   - same registers, base and index exchanged: section 4.
3. Form one hypothesis about the retail source from the rule, write that spelling, rebuild the one
   object and compare. Each of the examples above took one to five compiles once the rule was known.
4. If the natural spellings of that one spot do not match, leave the function. Dummy locals, repeated
   stores, casts to steer a register and reordered unrelated declarations are not the original code.

To measure something new, write a C file of small functions that differ in one property, compile it
with the project flags and read the disassembly. A useful probe for the rotation is a pair of
`if (A) B = a;` statements around the construct in question: the registers of the two parameter loads
show how many turns the construct took.

Checked against the 74 functions that differ from retail only in registers (44 scratch swaps, about 15
base/index swaps, about 15 callee-saved or mixed): seven were tried with these rules and five are exact
(`Arcade_CoinCollected`, `GizAction_SetAIMessage`, `SecurityDoors_AddGizmos`, `GizBuildItMul`,
`SetDrawGoldBrick`); `NuSpecialGetOnScreenFn` and the operand order in `Action_FaceLocator` stay open.

## 7. Registers that survive a call

A caller normally loses `EAX`, `ECX` and `EDX` at a call. VC8 makes an exception without any
link-time code generation: when the callee is defined in the **same translation unit** (before or
after the caller, `static` or not), the caller knows which registers the callee leaves alone and
keeps values in them across the call.

```c
__declspec(noinline) void note(void) { Counter = 1; }   /* touches no register */

int f(void *owner, int value, void *items) {
    if (Owner != 0) note();        /* xor ecx, ecx / cmp Owner, ecx / je / call note  */
    Owner = owner; A = value;      /* ...                                             */
    B = 0; C = 0;                  /* mov B, ecx / mov C, ecx   <- ECX still zero     */
    return 1;
}
```

With the callee in another unit the same source reloads everything after the call and uses
immediates (`mov B, 0`). So in retail code:

- a scratch register read after a call without being written again proves that the callee's body
  was in the caller's unit. It is unit-membership evidence that does not depend on addresses;
- the reverse also holds: if we keep a value in `ECX` across a call and retail moves it to `ESI`
  or reloads it, retail's callee was in another unit.

### The empty hooks

Retail calls several one-byte functions (`ret`) and keeps registers live across those calls
(`NuFParSuspend` pushes the `EAX` it loaded before the call; `fun_005fe910` keeps a zero in `ECX`
across two calls). The bodies were therefore visible, yet the calls are still there. That rules out
every ordinary empty function: VC8 drops a call to a visible empty body whether the function is
`static` or not, variadic or not, `__declspec(noinline)`, defined before or after the caller,
called through an inline function that returns its address, under `/Ob0`, `/Ob1` or `/Ob2`, with
`#pragma auto_inline(off)` or `inline_depth(0)`, with a non-void return type and no `return`, or
with a body of statements that compile to nothing. (`#pragma optimize("g", off)` keeps the call but
gives the stub a frame and tells the caller nothing.) A C++ `void f(...)` without a named parameter
keeps calls that pass arguments and drops calls that pass none.

The only form found that keeps a zero-argument call *and* tells the caller that `ECX`/`EDX`
survive is a naked body:

```c
__declspec(naked) void NuFileError(void) {
    __asm ret
}
```

It is not the original form: after a naked callee VC8 still treats `EAX` as lost, and retail keeps
`EAX` too (`NuFParSuspend` differs for that reason). As a measurement, with the hooks at 0x4ef790
and 0x5f7490/0x5f74a0 written this way inside `nucore_includes.c` and `nu3d_pc_includes.cpp`, seven
callers became exact and none was lost (`NuFParResume`, `NuMemFileClose`, `fun_005fe910`,
`NuDisplayListSkinPalette`, `PCGraphicsCreateColourTarget`, `...Format`, `...Size`), and five more
moved closer. The stubs are not in the source: the cleanup scans allow no naked functions, and the
form is known not to be the original. The hooks stay in their separate files until the real
mechanism is found; what is settled is that they belong to the unit of their callers. The five
names at 0x5f7490 take zero or two arguments, so they are one retail function.

Sites where retail keeps `ECX` across a direct call although our callee sits in another unit
(found by scanning retail for a read of `ECX` after a call, before any write):

| callee (our unit) | caller (our unit) |
|---|---|
| `TerrainDivideNonzeroPC`, `TerrainDiagnosticNoOpPC` (`terrain_diagnostic.c`) | `CheckCylinder` (3 sites), `CheckSphere`, `NewRayCastSetHandel`, `ReadTerrain` (`gameliball.cpp`) |
| `EpisodesConfigDiagnostic` (`episodes_diagnostic.cpp`) | `Episodes_ConfigureList` (`episodes.cpp`) |
| `FmvOptionError` (`pc_fmv_leaves.cpp`) | `NuFmvPlayV` (`nufmv_gen.cpp`) |
| `PCCharacterModelDiagnosticNoOp` (`nudebug.c`) | `APILoadCharacterModels` (`apiobject.c`) |

These callees belong in the caller's unit. `TerrainDivideNonzeroPC` is 54 bytes and retail calls it
instead of inlining it, so something in its original definition also blocked inlining. Moving
`TerrainDiagnosticNoOpPC` into `gameliball.cpp` as `void f(...)` raised `ReadTerrain` from 89.0% to
93.9%; it is not in this change because removing its prototype from the shared header flipped two
fragile functions (section 5).

## 8. Constants in registers (U8)

A constant used two or more times becomes a variable like any other (section 2): it gets a register
from its first use to its last, and stores of it are grouped where VC8 schedules them. At the end
VC8 also knows what every register holds, and it uses that:

- an immediate equal to a value some register is known to hold becomes that register
  (`push eax` for `push 0` after `test eax, eax / jne`);
- a constant close to one is built from it (`lea eax, [ecx+2]` for `return 1` while `ECX` is -1,
  `lea ebp, [edi+1]`).

So a U8 difference is a lifetime difference. Two causes were found:

1. **Statement order.** `NuRndrBeginScene` returns with `lea eax, [ecx+2]` and has `or ecx, -1` at
   its top, before fifteen stores of zero from `EAX`. The -1 was live from the start, so the first
   `= -1` assignment came first in the source (it is the first member of the struct). VC8 emitted
   that store later, next to the other -1 store, but the register was already taken:

   ```c
   currentScene.scene_id = -1;          /* first statement */
   currentScene.clear_alpha_4c = 0.0f;
   ...                                  /* the stores of 0 */
   currentScene.light_render_set = -1;
   return 1;
   ```

   With both -1 stores at the end the zero is dead by then, -1 reuses `EAX` and the return is
   `mov eax, 1`.
2. **A register that survives a call** (section 7). `fun_005fe910` holds zero in `ECX` across two
   calls to an empty hook; with the hook in another unit, as in our build, the three stores use
   immediates.

A value tested for zero and still in a register on the fall-through path is known to be zero
there, which gives `push eax` for a literal `0`. That needs the tested value in a register, which a
global read once for the test never is (`cmp mem, 0`); only a local copy read before the test
reproduced it. `CutScenes_BGLoadManager` stays open.

## 9. x87 operand order (U9, I25) and pops (U16)

`fld A / fmul B` against `fld B / fmul A`. Measured for one commutative `+` or `*`:

- The order the operands are written in has **no effect** when they are of different kinds. `a * b`
  and `b * a` compile the same, in C and C++, with or without casts to `double`, inside an inline
  member function or not. I25 as written (left operand first) is wrong for this case.
- By kind, the first one in this list is loaded and the other becomes the memory operand: a field
  through a pointer, a global, a local, a parameter. Two fields of the same pointer: the higher
  offset is loaded. Two parameters: the earlier one.
- Two operands of the same kind and rank (two globals, two members of one local): the **right**
  operand is loaded first, and here swapping the source does change the code.
- A field through a pointer that is read **more than once** in the function (before or after, any
  distance) changes sides against a parameter: it becomes the memory operand and the parameter is
  loaded. The number of uses of the parameter does not matter.

  ```c
  r = this->opacity * brightness;               /* fld opacity / fmul brightness */
  r = this->opacity * brightness; g(opacity);   /* fld brightness / fmul opacity */
  ```
- Against a local the same field mostly stays first, and in an expression like
  `m->pos.x + right->x * m->scale` the first line can change with what the function did with `m`
  before it (a read of another field, an early `return`). That part is not explained; it behaves
  like an ordering by an internal number, not by anything in the expression. `DrawBarMeter`,
  `GenLinearPoints` and `TransformGameMessages` differ from retail only there and stay open.

A second round of micro-tests on `p->field += G` (a global `G`, the shape of the 24 functions whose
only difference is one swapped `fld` / `fadd` pair) narrows the unexplained part:

- The written form never matters: `p->a += G`, `p->a = p->a + G`, `p->a = G + p->a`, a named local
  for either side, an inline function or a macro all give the same pair.
- Alone in a function the global is loaded first (`fld G / fadd [eax+12]`), except for the field at
  offset 0, which is loaded first itself.
- In a run of such statements on one global only the first loads the global first; the later ones
  load the field first. With two globals or the offset-0 field in the run the choice alternates by
  position, not by which global is used.
- Statements elsewhere in the function change the pair, before it and after it. Two forms that emit
  the same instructions can leave a different pair later on: `p->i = p->j; p->i++;` against
  `p->i = p->j + 1;`, and `p->k = p->i = p->j;` against the two assignments written apart. Repeating
  an expression against naming it in a local never changed it.

So a lone swapped pair is not a statement about that expression. It says that the original function
had a different statement structure somewhere, in a form that leaves no other trace. `ForcedBackCode`
shows it: the micro-test gives retail's `fld FRAMETIME` when the float store before the statement is
removed and ours when it is there, and retail has both.

What to try on a U9 difference: count how often the field expression occurs in the function (a
local read once in retail where we read the field twice, or the reverse); for two operands of the
same kind swap them; parentheses (I31) for longer expressions.

When two values on the x87 stack die at the same branch, ours pops the one that has been on the
stack longer first (`fstp st(1)` then `fstp st(0)`), retail in `LevelComplete_LSW_Update` the newer
one (`fstp st(0)` twice). Declaration order, a named local for either value, the order of the later
compares and nesting did not change it. Not explained.

## 10. The last `if (c) return 1; return 0;` (U18)

VC8 turns the final pair into arithmetic (`neg / sbb / add 1`) when the `return` after the `if` is
reached only by falling out of that one `if`. It keeps the compare and branch when that `return` is
shared with another path. Tail merging of equal `return` statements happens later and does not
count; the sharing has to be in the source:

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

With `return 0;` inside the "pc" arm and a second `return 0;` at the end, the last test is
converted. `Text_IsOtherPlatformWord` is exact this way. A `&&` or `||` of two tests in the last
`if` has the same effect, because both tests jump to one block. `CanWearHatsInFreePlay` needs the
opposite shape (one merged mask test that still branches) and stays open.

## 11. Instructions that move (I4)

About 1,300 instructions sit at another place in our build than in retail, and 100 functions
(55 KB) differ in nothing else. Two mechanisms are measured.

**A test moves up.** The `test` or `cmp` of an `if` is emitted as early as possible: directly after
the last instruction that changes the flags, in front of all the `mov`, `fld` and `fstp` of the
statements between. It keeps its place next to the jump when one of these lies between:

- a loop, also one that VC8 unrolls completely (`for (i = 0; i < 5; ++i) p->v[i] = 0;`),
- a call or another branch,
- a store that may change the tested value: through another pointer, to a global, through a local
  pointer. Stores to other members through the same pointer do not stop it, also not `memcpy` or a
  struct copy into a member.

```c
p->g &= ~0x15;                 /* and  [eax+28], ~0x15                       */
p->a = q->a - p->d;            /* test byte ptr [eax+24], 0x80   <- moved up */
p->b = q->b + p->d;            /* fld / fsub / fstp ...                      */
if (p->fl & 0x80) k(p);        /* je                                         */
```

So a `test` that retail has early and we have late names a barrier in our source that the original
did not have, and the reverse. `AddPart`: retail tests `part->flags` more than 50 instructions before the jump;
our five zero stores were a loop. Written as five statements the test moves up (99.51% to 99.94%).

**Two bitfield stores merge late.** `p->b13 = 0; p->b15 = 0;` becomes one `and` with both bits, and
it is placed where the second statement is, after the first instruction of the statement that
follows: `fld [eax+12] / and [eax+16], 0xffff5fff / fadd G`. The same mask written as
`p->flags &= 0xffff5fff;` gives `and` first. An `and` or `or` with several bits that has one
instruction of the next statement in front of it is therefore the mark of a bitfield in the
original. `PreResetCode` has it on the player flags at `0xe24`.

**A static global can be moved past anything.** A store to a global that only its own file can see
(`static`, address never taken) cannot be changed through a pointer, so VC8 moves it past loads and
calls that an ordinary global blocks. `EmperorFightA_Reset`: retail stores the two route masks after
the first loads of the loop that follows; with the masks `static` it is exact. The reverse holds as
well and is the common case. All 2,886 globals that a single file uses were made static in one run:
365 exact functions were lost and 24 gained, so most of them are ordinary globals in retail. The 54
whose users only improved are static now (14 more functions exact, none lost); 2,477 changed nothing
and stay as they were.

The reverse was tested as well: `static` removed from our 873 static file-scope variables loses 190
exact functions and gains one, so the statics we have are right.

**Members of one global struct block each other, separate globals do not.** With a variable index a
store to `State.b[i]` may change `State.a[i]`, so a compare of `State.a[i]` stays behind the store.
Two separate global arrays never alias and the compare moves in front of the store.
`LSW_Hub_InitAI` shows it for the counter locator arrays at `0x87b49c` and `0x87b4ac`: retail
compares the first before it stores the second, so they are two globals in the original and not
members of our `HubAiMusicState`. Not changed here (37 uses).

The other moved instructions seen in the sample are statements in another source order (I4, move the
statement) and the place of a `pop` in the epilogue, which was not studied.

## 12. Not explained

- The exact form of the loop weight (4, 12, 16 per use for depths 1 to 3, plus half a use per loop) is
  measured, not derived; a use under an `if` inside a loop weighed 6.
- The ordering key behind section 4 for compiler-derived offsets.
- What breaks an exact priority tie (section 5).
- The natural form of the empty hooks (section 7): visible to the caller, not inlined, not dropped,
  `EAX` preserved.
- The context effect on x87 operand order and the x87 pop order (section 9).
- Instruction order (I4) and block placement (U13 to U15, U19, U21) were not studied.
