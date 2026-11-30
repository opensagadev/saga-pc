# How VC8 generates code

How Visual C++ 2005 SP1 (`c2.dll` 14.00.50727.762, project flags `/O2 /Gy /GS /MT`) chooses
registers, operand order, instruction order, stack slots, inlining and block layout, and which
ordinary source differences move each choice. The catalogue of source spellings (I and U numbers)
is [vc8-idioms.md](vc8-idioms.md); this note explains the mechanisms behind it.

Rules marked *read from c2.dll* were read from the compiler's code generator and confirmed by
tracing the compiler under a debugger on micro-tests and real units; the internal routine names are
given so that a rule can be found again. The other rules were measured with the real compiler on
small test functions, one property varied at a time, and checked on real functions. No compiler
switch prints these decisions.

The short version: a difference is rarely arbitrary. It says that a value in our source has another
use count, lifetime or kind than in the original, or that a statement, local or block is shaped
differently, usually a little *before* the first differing instruction.

## Contents

1. [Working method](#1-working-method)
2. [Build environment](#2-build-environment)
3. [Two kinds of values](#3-two-kinds-of-values)
4. [Variables: priority, then a fixed register order](#4-variables-priority-then-a-fixed-register-order)
5. [Temporaries: the rotation EAX, ECX, EDX](#5-temporaries-the-rotation-eax-ecx-edx)
6. [Base and index order in an address (U1)](#6-base-and-index-order-in-an-address-u1)
7. [Symbol ids and fragile functions](#7-symbol-ids-and-fragile-functions)
8. [Registers that survive a call, and the empty hooks](#8-registers-that-survive-a-call-and-the-empty-hooks)
9. [Constants in registers (U8)](#9-constants-in-registers-u8)
10. [x87 code](#10-x87-code)
11. [Instruction order (I4)](#11-instruction-order-i4)
12. [Stack slots and frame size](#12-stack-slots-and-frame-size)
13. [Inlining](#13-inlining)
14. [Marks of an inlined helper or a second variable](#14-marks-of-an-inlined-helper-or-a-second-variable)
15. [Returns, guards and loops](#15-returns-guards-and-loops)
16. [Not explained](#16-not-explained)

## 1. Working method

1. `python3 tools/matching/whyline.py <function>` lists each differing spot with the source lines
   behind our side. Read the **first** spot only; later spots are usually the same shift carried
   forward.
2. Look at the diff class (`diff_class` in `matching.json`, summary with `python3 tools/diffclass.py`)
   and the idiom tags (`python3 tools/idiomscan.py <function>`). The class names the section to read:
   - `registers`: sections 3 to 7 and 9. Classify the swap: `EAX`/`ECX`/`EDX` among themselves is a
     rotation out of step (section 5); `ESI`/`EDI`/`EBX`/`EBP` among themselves is priority or
     interference (section 4); scratch against callee-saved is a value live across a call on one
     side only, or all three scratch registers busy on one side; same registers with base and
     index exchanged is section 6.
   - `stack`: section 12. `registers+stack`: often one local too many or too few (sections 3 and 12).
   - `operands`: branch targets and encodings, mostly block layout (section 15) or an immediate
     replaced by a register (section 9).
   - `operand-shape`: a memory operand folded on one side (I76), signedness or width (I11, I26).
   - `reordered`: section 11. `structural`: source structure; start with the idiom catalogue.
3. `python3 tools/matching/callset.py <function>` shows calls that only one side makes: a helper
   inlined on one side (section 13), a callee in another unit (section 8, I33, I67), a stub.
   `python3 tools/matching/refscan.py <unit>` shows data, literals and conversion constants that
   only one side reads (I64).
4. Form one hypothesis from the rule, write that spelling, rebuild the one object and compare. Each
   rule here closed its examples in one to five compiles once it was known.
5. If the natural spellings of that spot do not match, leave the function. Dummy locals, repeated
   stores, casts to steer a register and reordered unrelated declarations are not the original code.

`python3 tools/matching/permute2.py <function>` tries random natural rewrites
(`tools/matching/mutate.py`). Nearly all its exact finds rely on a compiler-steering temporary (the x87
key of section 10), which is not allowed source: use it to **locate** the deciding expression, then look
for the natural statement with the same effect. `tools/matching/idiomfix.py` applies one idiom's
rewrite to every tagged function. After a header change, a unit move or a removed `noinline` mark, run
a full match and compare per-function percent (`tools/matching/unitscore.py`), not only the exact count.

Pitfalls that look like code differences: a wrong size in `config/symbols.csv`; a call to the wrong one
of two byte-identical helper copies (retail has one matrix copy per unit, for example); a second
definition of the symbol in another unit (`tools/match.py --function` prints two pairs, and does not
rebuild the object); a helper invented to explain an inlined shape. Retail keeps an out-of-line copy of
every inline helper (section 13), so find it in `config/symbols.csv` or by its bytes in the retail
image; a helper with no copy did not exist.

The Android build of the same engine (GCC) is evidence for control structure, locals and helper calls,
but GCC removes null tests after a dereference, folds float against double literals, and does not
distinguish `x op= y` from `x = x op y` or `for` from `while`. A low match of the Android body predicts
a decompiler-shaped body here.

To measure something new, compile a C file of small functions that differ in one property with the
project flags. A probe for the rotation is a pair of `if (A) B = a;` statements around the construct:
the registers of the two parameter loads show how many turns it took.

## 2. Build environment

Tested tree-wide, so not a cause of any open difference: `/O2 /Gy /GS /MT` hold for every unit (about
170 option and pragma variants per unit gained nothing); the compiler revision (no retail shape asks for
another); link-time code generation (none: the Rich header lists 199 C and 282 C++ objects of build
50727); a precompiled header (any PCH changes the register-argument convention of static functions and
loses exact functions, so that convention depends on front-end state); wrong types and struct layouts
(under 5% of the differing functions); bitfields against masks, bulk `static`, helper macros, folding
single-use locals and declaration counts in headers. A single function that reacts to a pragma
(`strict_gs_check`, `check_stack`) points at a source cause: a character buffer, a frame of a page or
more. Never commit a pragma.

## 3. Two kinds of values

| kind | what it is | how it gets a register |
|---|---|---|
| variable | a value with two or more uses, or two or more assignments, after copy propagation: locals, reused parameters, common subexpressions, a pointer loaded once and used twice | by priority, first free register in a fixed order (section 4) |
| temporary | a value assigned once and used once: a field loaded for one store, a parameter loaded for one use, the address in `*p->q = 0`, a `setcc` result used as an index | the next register in a rotation (section 5) |

A local that is assigned once and used once is a temporary: VC8 substitutes it into its use, so naming
an intermediate value usually changes nothing. The exception is a value the compiler may not move: a
field loaded into a local *before* a store that might alias it stays a variable (`SetDrawGoldBrick`,
section 5).

## 4. Variables: priority, then a fixed register order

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
  integer constant and global or function address the function uses more than once (section 9).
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
candidate with the higher internal number (section 7).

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
allocator but a different operand for address ordering (section 6).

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

A static function that VC8 calls with register arguments gets them from the same rules applied inside
the callee: the parameters are variables there. With equal counts the last parameter gets `EAX`, the
one before it `ECX`, then `EDX`; a returned struct's hidden pointer prefers `EAX`.
`void f(V *out, const V *a, const V *b)` receives `a` in `ECX`, `b` in `EAX`, `out` in `EDX`;
`V f(const V &a, const V &b)` receives `a` in `EDX`, `b` in `ECX`, the result pointer in `EAX`. So the
registers of a static helper show its parameter list and whether it returns by value (I55, U5).

- The convention follows the callee's body. A caller that pushes an argument retail passes in a
  register is fixed in the **callee**: a callee with the wrong block structure takes that parameter
  on the stack and every caller differs. Fix the callee first; the callers follow
  (`EduiProcessMenuInteract` made `eduiProcessInteracts` exact unchanged).
- Parameters modified in place keep their incoming register: `x <<= 4; y <<= 3;` on the parameters
  shifts the argument registers (`EduiDrawDisabledItem`); copies (`i32 left = x << 4;`) do not.
  `name -= 2` gives `sub eax, 2`, a copy `p = name - 2` gives `add eax, -2` (`FS_PrevNameLen`).
- A small file-local helper whose pointer parameter arrives in `EAX` in ours, while retail reads it
  from the stack, is not `static` in retail (`getnextdatapoint`).

## 5. Temporaries: the rotation EAX, ECX, EDX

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

## 6. Base and index order in an address (U1)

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

The last row depends on field offsets, so treat it as two spellings to try. Exact this way:
`GizAction_SetAIMessage` (`argument += NuStrLen("Val") + 1; value = NuAToF(argument);`),
`SecurityDoors_AddGizmos` (the world parameter copied into a local, as its exact siblings do),
`NuTexAnimProgRead` (a bump allocation from a `VARIPTR`: the buffer aligned in place, the pointer read
back, then the buffer advanced with `+=`, not a local pointer plus a size written back).

## 7. Symbol ids and fragile functions

Read from c2.dll and proven on `BoulderSpawn`. The allocator also makes candidates for constants,
among them the **address** of every global or function used more than once. They sit in a table of
64 buckets (`ImmedHashTable`, `GrgImmedTupleHash`): an integer constant in bucket `value & 63`, an
address in bucket `symbol id & 63`. Candidates are numbered in bucket order, and the numbers break
every full tie. The symbol id is one counter per translation unit: a global, function, string
literal, float constant or static local gets the next id when the unit first uses or defines it.
Types, prototypes, unused declarations and macros create no symbol.

So everything the unit uses before a function shifts later ids, and a function flips when two of its
address constants change order modulo 64 (`BoulderSpawn` is exact for 0 to 5 extra referenced externs
at the top, differs for 6 to 49, is exact again from 50, with period 64). A header edit flips a
function when it changes what is used or compiled: an inline function, a data definition, a literal;
one added declaration or struct view in a shared header moved unrelated functions measurably.

A scan of every uniform shift 1 to 63 over nearly all units made no differing function exact. Only four
exact functions react: `BoulderSpawn`, `BlockadeRunnerDEjectCreature`, `FixUpLevels` and
`BoltTypes_Configure` (docs/fragile-flips.md). If one of them flips after an unrelated change, it is
this effect: restore it by moving a declaration or reference, not by editing the function, and do not
tune headers to fix other functions.

## 8. Registers that survive a call, and the empty hooks

A caller normally loses `EAX`, `ECX` and `EDX` at a call. When the callee is defined in the **same
translation unit** (before or after the caller, `static` or not), VC8 knows which registers the callee
leaves alone and keeps values in them across the call.

```c
__declspec(noinline) void note(void) { Counter = 1; }   /* touches no register */

int f(void *owner, int value, void *items) {
    if (Owner != 0) note();        /* xor ecx, ecx / cmp Owner, ecx / je / call note  */
    Owner = owner; A = value;
    B = 0; C = 0;                  /* mov B, ecx / mov C, ecx   <- ECX still zero     */
    return 1;
}
```

- A scratch register read after a call without being written again proves that the callee's body was
  in the caller's unit; a value retail moves to `ESI` or reloads where we keep it in `ECX` says the
  callee was elsewhere. This is unit-membership evidence independent of addresses (I33, I67).
- Exception: VC8 does not use the register summary of an `inline` function (a COMDAT the linker may
  replace). Retail saving a value in `ESI`/`EDI` across a same-unit callee that leaves scratch
  registers alone means the callee was `inline` (`PC_SHADER_MATERIAL_FILTER::HasLayer` with
  `inline bool ...::UnfilteredHasLayer`).

### The empty hooks

Retail calls many one-byte functions (`ret`) and keeps registers live across those calls, so the bodies
were visible, yet the calls stay. VC8 deletes a call to any visible function with no side effect in its
intermediate code, whatever its linkage or inline marks, and a naked `ret` stub loses `EAX`. What
reproduces retail is a function that (1) cannot be inlined at the call and (2) has one side effect that
exists in the intermediate code and vanishes later: a store through a pointer to its own local.

```c
void PCGraphicsError(const char *format, ...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}
```

The body compiles to `ret`, the calls stay, and callers know that `EAX`, `ECX` and `EDX` survive. They
still reload memory and address-taken locals, so a value retail holds in a register behind such a call
was a local in the original. It reads as what is left of a report function whose print was
compiled out; the exact original statement is not known, and this stand-in was accepted by the project
owner.

- **C++ units**: define the variadic hook before its callers.
- **C units**: declare without a prototype in the header (`void NuFileError();`) and define it
  variadic in the callers' unit. Calls with any number of arguments stay. A K&R definition with `n`
  parameters fails: a call with exactly `n` arguments is inlined and deleted. Look at the pushes before
  each hook call: unprototyped hooks take arguments (`NuAllocBadPointer(size, file, line)`).
- **Predictive rule**: a one-byte function called from one unit only, at or directly before that
  unit's address range, is that unit's own report function. Putting such hooks in separate
  `*_diagnostic` files costs the callers their register knowledge. Names that fold to one address are
  one function (five names at 0x5f7490 are `PCGraphicsError`). Not every one-byte function is local:
  0x4ef7b0 (`NuFileRetry`) is external. A hook whose calls keep registers in two of our files is
  evidence that the two files were one unit (the cutscene pair at 0x4fff00).
- Changing a hook's declaration in a shared header can flip fragile functions (section 7), so a hook
  move that needs a header change is checked with a full match.

## 9. Constants in registers (U8)

A constant used often enough becomes a variable (section 4): it holds a register from its first use to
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
4. **A register that survives a call** (section 8). `fun_005fe910` holds zero in `ECX` across two calls
   to an empty hook of its unit.
5. **A zero from `memset`.** A run of adjacent clears from `xor eax, eax`, with later `= 0` stores
   reusing that register, is a small `memset` (I75).

A value tested for zero and still in a register on the fall-through is known to be zero there (`push
eax` for a literal `0`). That needs the tested value in a register, which a global read once for the
test never is; only a local copy read before the test reproduced it.

## 10. x87 code

### Operand order (U9, I25)

Read from c2.dll and confirmed with predicted micro-tests: the optimizer sorts the operands of **every
commutative operation** by an internal key (`FactCanonSort`, key from `OptCmpHashVal`), larger key
first. Code generation loads the first operand and uses the second as the memory operand. The same sort
orders the terms of a sum and the operands of integer `add`, `imul`, `and`, `or`. The written order
matters only between equal keys; `a * b` and `b * a` compile the same.

1. **Plain variables** sort by their symbol number: parameters numbered from 1 starting at the *last*
   parameter, then locals in declaration order, then globals, statics and externs from 0x20 in the
   order of their **first reference in the function**. So a global is loaded before a local, a local
   before a parameter, a later local before an earlier one, an earlier parameter before a later one,
   and of two globals the one first mentioned later. `use(B); return A * B;` gives `fld A / fmul B`.
2. **A field through a pointer used once** beats every plain variable. Of two fields the one whose
   pointer has the higher number is first, then the higher offset (fields of one by-value struct
   parameter therefore load higher offset first, I79).
3. **A field through a pointer held in a compiler temporary** (the pointer is used more than once):
   the key depends only on the temporary's number modulo 4. A multiple of 4 loses against any
   variable (`fld G / fadd [eax+4]`); the other residues win.
4. Constants sort last. A deeper subexpression is loaded before a shallower one.

Rule 3 is the lone swapped pair that no rewrite of the expression fixes. The temporary's number comes
from a per-function pool, so it depends on values created **before** the pair and nothing after it.
Measured shifts for the code before the pair:

| source form before the pair | shift |
|---|---|
| a statement of constants only; a named local copy of an int value; `&&` against nested `if`; chained assignment; `x += y` against `x = x + y`; casts; dead code; inline helper against open code | 0 |
| a plain load-and-store statement | +3 |
| one operator, cast, compare, `if` or `?:` on a loaded value | +4 |
| a second condition joined with `&&` | +5 |
| a float field put in a named local and then compared, against comparing the field | +1 |
| a flag tested as a bitfield member, against `(flags & MASK) == 0` | +1 |
| `a = b; a++;` against `a = b + 1;` | +1 |
| `float l = p->a; l *= 2.0f;` against `l = p->a * 2.0f;` | +1 |
| `x = c ? 0 : x;` against `if (c) x = 0;` | +1 |
| `switch` with one case against `if` | -1 |
| a local pointer alias used for the access (`NUVEC *v = &o->pos;`) | +1 or more |

Temporaries are recycled from a free list and keep their number, so the table holds for small functions
and for statements shortly before the pair. Order to try: the flag tests before the pair (bitfield or
mask), float values read twice (local or second read), increments written apart, and the earlier
statements that write either operand (compound assignment against a copy through a second local:
`point.y -= 10.0` and not `point.y = start.y - 10.0` made `SplineObject::GenLinearPoints` exact).
`Animate_DROIDEKA` and `Animate_SUPERBATTLEDROID` are exact with the second read of
`pad->input_magnitude` through a float local.

### Other float differences

Operand order is one family among several. By the first float difference of all differing functions
with float code: 42% a value read, stored or cached another number of times, 21% this operand sort, 11%
statement or load order, 7% `fldz`/`fld1` kept on the stack by use count, 3% `fiadd m` against `fild`,
about 16% stack-mapper decisions on equal input.

- **`fxch` before an operation** (`X87StkRaiseAndMapSrcsToST0X`): operands arrive in sorted order. With
  either on top there is no exchange. With neither on top, the operand that dies here is exchanged to
  the top (the first one if both or neither die). Both on the stack and both dying gives the popping
  form (`faddp`). If the first-sorted operand lives on and the other dies, the compiler emits
  `fld st(i)` and a popping operation. So a differing `fxch` means another sort, another value loaded
  last, or one operand with a later use in one build only. A lone `fxch` before two float argument
  stores means the two arguments were written in the other order.
- **Pops of dead values** (U16, `InsertExitToEntryAdjustments`): float values get pseudo registers from
  the integer allocator; values that die on a branch edge are popped in ascending register number,
  each at whatever depth it lies. Of two float values of equal priority the one first referenced
  earlier gets the lower register. Levers: the order of the two values' first assignments or uses.
- **A store and reload right after a load** (`fld [p+f] / fstp [slot] / fld [slot]`) is a named float
  local with two or more uses (`float v = p->field;`). Reading the field at each use gives separate
  loads and `fcompp`. An inline helper's float parameter and `(f32)` casts of doubles make the same
  pair, so check which value round-trips. A float local used once as a call argument leaves no pair:
  if retail has none, the value was computed in the argument.
- **Constants kept on the stack.** A float or double **literal** (or a macro for one) used twice is
  loaded once and kept on the x87 stack (`fld K; fmul st(1), st(0); fxch`), at its first use in source
  order. An `extern const` from `src/float_constants.c` is re-read at each use (`fmul qword [K]`), for
  f32 and f64 alike. Retail keeping it means a literal in the original (`CloakMovement`, with the macro
  in place of `AIPathAngularScale`; `InitSurfaceInfo`, `2000000.0f` written at both uses).
- **`fimul [mem]`** is an int in memory times a float literal; a `double` constant or cast gives `fild`
  and `fmul qword`. Where the int is a call result both spellings compile the same, but a following
  constant factor (`* -100.0`) is folded into a new double, so the two-factor form is the only neutral
  one. An inner `(f32)` cast on a double subexpression adds an `fstp`/`fld` pair.

## 11. Instruction order (I4)

VC8 keeps independent statements in source order with four exceptions: a test moves up, merged
bitfield stores move down, a store to a static global floats, and a single-use value sinks to its use.

**A test moves up.** The `test` or `cmp` of an `if` is emitted directly after the last instruction that
changes the flags, ahead of the `mov`, `fld` and `fstp` of the statements between. It stays next to
the jump when one of these lies between: a loop (also one VC8 unrolls completely), a call or another
branch, or a store that may change the tested value (through another pointer, to a global, through a
local pointer; stores to other members through the same pointer, `memcpy` and struct copies into a
member do not stop it).

```c
p->g &= ~0x15;                 /* and  [eax+28], ~0x15                       */
p->a = q->a - p->d;            /* test byte ptr [eax+24], 0x80   <- moved up */
p->b = q->b + p->d;            /* fld / fsub / fstp ...                      */
if (p->fl & 0x80) k(p);        /* je                                         */
```

So a test retail has early and we have late names a barrier our source has and the original did not:
`AddPart`'s five zero stores were a loop in ours; written as five statements the test moves up.

**Two bitfield stores merge late.** `p->b13 = 0; p->b15 = 0;` becomes one `and` placed after the first
instruction of the next statement (`fld [eax+12] / and [eax+16], 0xffff5fff / fadd G`); the mask form
`p->flags &= 0xffff5fff;` gives the `and` first. A multi-bit `and`/`or` behind one instruction of the
next statement marks a bitfield in the original (`PreResetCode`, player flags at 0xe24).

**A static global can be moved past anything.** VC8 has no type-based alias analysis: an ordinary global
is reloaded after every store through a pointer and its stores stay in order. A global that only its
file can see (`static`, address never taken) is neither, so its stores move past loads and calls and
its value stays in a register across stores through unrelated pointers.
- Retail storing a global one or two instructions later than ours, or keeping a global in a register
  across stores through a pointer, says the global is `static` (`EmperorFightA_Reset`,
  `CharScenes_Init`, `bgProcWorker`), also when a header carries an `extern` for it (`active_menu`).
  The reverse (reloads after every store) says external linkage.
- Decide per global with all users checked. Bulk `static` on all single-file globals lost far more
  than it gained, and removing `static` from our statics lost 190 exact functions, so the statics we
  have are right. A global that improves some users and worsens others can still be static when the
  worse users keep a local copy of it (`gp_cam`: write `gp_cam->...` directly).
- `static volatile` combines both properties (`debris_control_stack_lock`).
- Members of one global struct block each other, separate globals do not: with a variable index a
  store to `State.b[i]` may change `State.a[i]`. Retail comparing one array before storing the other
  means two globals, not one struct (`LSW_Hub_InitAI`, 0x87b49c and 0x87b4ac; not changed).

**A volatile store holds back the last argument push.** Before a call VC8 normally emits all argument
pushes and then the preceding global stores; a store to a `volatile` global keeps the last push between
the stores. Retail pushing the last argument before two or three global stores, ours between them,
means the last stored global is not volatile in retail (`LevelStreaming_Update`, `abort_load`). Reads of
a `volatile` are never folded into a memory operand (I66).

**A value used once is computed at its use, a value used twice where it is defined.**
`int x = <expr>; ...; use(x);` with one use is substituted into the use. It moves down past calls and
stores as long as its operands cannot change: parameters, locals and constants cross everything; a
memory load stops in front of the first call or store that may alias. With two or more uses the value
is computed at its definition. An expression written out twice is computed once at its first
occurrence, and its operands then have two uses and stay. So:
- retail computes early what ours computes at its use: the value had two uses in the original (the
  expression written out at each use, or the local read once more): `NuRndrLineRect2di` is exact with
  `fx + fwidth` and `fy + fheight` written at each use;
- retail computes at the use what ours computes early: the original had one use;
- `x = b->x; y = b->y; z = b->z; a->x = x; a->y = y; a->z = z;` loads y, z, x then stores x, y, z;
  `a->x = b->x; ...` gives load and store pairs in order;
- `= 0` statements that come after float conversions in the source are hoisted before them
  (`NetReplicator` constructor).

**What the order does not depend on** (not worth trying): independent stores, load and store pairs and
calls keep their order; the operands of a commutative integer operation are sorted (section 10); the
order of independent single-use definitions; where the source first names a parameter (it is loaded
one instruction after the load that precedes its first use); the order of prologue pushes and
epilogue pops, which follows the registers. Call arguments are evaluated right to left and pushed one
load late; pushes that come earlier are register pressure. Folding single-use locals or hoisting
repeated loads in bulk is not a lever either: about half of such edits change nothing and the rest go
both ways.

**Two stores of the same value.** `a = b = 0;` stores `b` first and leaves the stack slots where section
12 puts them; two statements store in statement order and also mirror the slots. Use the chain when
retail stores the second variable first with unchanged slots (`AITriggerSetSysProcess`,
`ShaderCompilerDictionary::EmitAttribute`). It does not hold for a declaration initialiser next to a
`for` initialiser (`edpush_Load`).

## 12. Stack slots and frame size

Read from c2.dll (`StkStackAlloc`, `CollectStackElements`, `ColorStackElements`) and confirmed by
micro-tests. This replaces the earlier rule I71.

- Every stack value (local, parameter, compiler temporary) is counted once per operand occurrence in
  the final code. Loops do **not** weigh more here. Counts are taken **before** equal code is merged.
- Values are sorted by size ascending, then count descending. Between equal size and count the one
  whose **last** reference comes earlier is first, in source operand order (the operand sort of
  section 10 may reorder the emitted loads afterwards). First use and declaration order play no part.
- Slots are made in that order. A value joins the newest slot whose users it does not overlap in
  lifetime and whose size is at least half its own, else it opens a new one. Lifetimes are the
  compiler's liveness, not source scopes. A local whose address is taken overlaps everything.
- The slots are re-sorted (count per byte, descending, ties permuted) only when the frame exceeds 0x80
  bytes or the function has a `/GS` cookie. Below that the creation order stays: integers below a
  12-byte vector whatever the counts, then by count. The first slot lies at the lowest address.
- Locals may be packed into a parameter's home slot when the function has no cookie: the parameter
  must be referenced at all, and every read of it from the stack must lie in the function's **first
  basic block**. If the frame is still 0x70 bytes or more afterwards, the packing is undone. A struct
  parameter never lends its slot. A one-byte local may land in a dead parameter's home, so a byte
  local at a parameter offset is not an assignment to the parameter.

Read our slots from the `/FAsc` listing (`_end$ = -12`, block locals as `_alpha$106101`, temporaries as
`tvNNN`; `whyline.py` writes one) and name each retail access with them. What the frame says about the
source:

- **Another frame size** is another number or size of stack values or another overlap of lifetimes: one
  local reused for two purposes against two locals, an inline helper's by-value parameter or result, a
  value that got a register on one side.
- **A slot permutation** in a frame under 0x80 names two locals whose operand counts or last uses are
  the other way round. Count the stack operands per slot in retail first. Usually one local against
  two: a value stored back into an existing variable (`radius = radius * k; f(-radius)`) where the
  original used a fresh local, or the reverse (`ClassEditor::FocusSelected`). With equal counts swap the
  operands of the last expression that uses both (`Action_RaceOpponent`). Where retail's order cannot
  come from the counts visible in its code, the source repeated a test of that local on several paths
  that VC8 merged (`GizTurrets_OpponentSelection`: the distance test written in each branch instead of
  one shared test behind a `goto`). Values that share a retail slot are one variable (`Signals_Draw`,
  `KaminoE_UpdateSlave1`); roles swapped between two slots mean the source used the variables the
  other way round (`SlowWeaponIn`: clamp `finish` to `end`, not the reverse).
- **A parameter's home slot.** Retail without a frame, writing a local into `[esp+4+4k]` where ours has
  `push ecx` and a slot of its own: the original read parameter `k` before any branch, typically
  `T *typed = (T *)param;` at the top (`edpartChangeDebrisPerSec`, `cbPtlChangeCutOff`). A frame 4 bytes
  larger in ours with float temporaries of an inlined helper, where retail uses the home slot of a
  parameter that lives in a register for the whole function: the parameter was copied into a local at
  the top (`i32 packed = colour;`) and so died in the first block (`OccluderDrawTriangle`). A local
  that takes a parameter's slot in ours while retail gives it its own: the local was declared before the
  declaration that reads the parameter (`NetworkObjectManager::SendPushMessage`).
- **Space nobody uses.** A frame larger by `4n` next to a loop of calls whose results ours discards: the
  results went into a local array that VC8 kept after removing the dead stores
  (`PC_INPUT_RUNTIME::SelectConfiguration`). A dead zero store into an otherwise unused slot: a small
  struct built in a local with `memset` and then copied (I75). A 16-byte gap after three 4-vector rows:
  a whole matrix with rows 0 to 2 used (I84).
- **A `/GS` cookie** appears for a local array of 1 or 2 byte elements longer than 4 bytes, or a struct
  that holds one. A cookie in ours only is an invented byte array; in retail only, a missing character
  buffer.
- **Initialisation position.** `i32 n = 0;` at the declaration can give a stack slot and a store at
  entry where `n = 0;` right before the first use gives a register (`GameObjectRotation`). Where a loop
  counter is initialised (`index = 0;` before the guarding `if`, or in the `for`) can move other
  variables between register and stack (`Action_SetMaxMovementRange`).

## 13. Inlining

Read from c2.dll (`ShouldInlineInlinee`, `InlineeIsTooBig`, `ShouldInlineCallTuple`, `InlBenefit`) and
measured.

- A helper call that is the last thing its caller does (the last statement, the last statement of a
  final `if` block, `return H();`) is inlined at any size.
- Other calls are a cost against limits. A caller may grow by twice its size (at least 1000 nodes). A
  same-unit callee is inlined when its net size (optimised size minus argument benefits) is under 14,
  where a static callee with one call site counts one third and with `n` sites loses `1/(2n)`;
  otherwise when the net size weighted by the call site's block frequency is under 74. Roughly: about
  12 plain field copies, 7 statements of the `a = b + c` kind, 5 if the callee contains a call or a
  branch.
- So one callee can be inlined at one site and called at another in the same caller, and the number of
  call sites matters (and with it `static`). The `inline` keyword and the definition order do not.
  `__forceinline` always wins. Retail was not built with `/Ob1`. (`NETMESSAGE(u32)` in
  `NetworkObjectManager::PeerJoined` costs 75 against 74 and is called, as in retail.)
- A call to an empty variadic function behind the helper call takes away the tail position, and inside
  a helper it makes the helper too big for some sites, although it leaves no code. An empty function
  with a fixed parameter list has no such effect.

So a big helper that retail inlined was called last in its caller and needs no mark, and a small helper
retail calls where we inline had a trailing or inner report call in the original, or a longer body
(member-wise copies against a struct copy). Most `noinline` marks in the tree were not needed; check a
mark removal with per-function percent, not only the exact count.

Every inline function VC8 expands (a `static` or `static inline` free function, an in-class member, a
template member) still leaves a standalone COMDAT copy in the object, and the retail link kept such
copies. Retail's unreferenced copies of small helpers come from this (I48, I65); a missing copy cannot
tell an in-class inline from a macro. (An earlier version of this note said in-class members leave no
copy; that was wrong.)

## 14. Marks of an inlined helper or a second variable

VC8 does not emit a register copy when an expression is assigned to a local; it computes straight into
the local's register. These shapes in retail therefore name something the original had.

- **A `mov regB, regA` that only retail has** is a second source variable for one value:
  1. an inlined method or helper called on a value just stored or loaded; its `this` or parameter is
     the second variable (`OcclusionManager::BeginFrame`: `building_set->Clear();`);
  2. a memory expression read twice in a conditional: `size = member->size > 0 ? member->size :
     type->size;` gives `mov ecx, [..] / test ecx, ecx / mov edi, ecx`
     (`NetChangedReplicator::CheckSumObject`);
  3. a value stored into a field and read back: `info.connection = &path->...;
     connection = info.connection;` (`Action_GoToOriginalPath`).
  An ours-only copy is the reverse. About 40 copies next to calls are argument set-up for a static
  callee with register arguments (section 4), not this rule.
- **A value loaded into a scratch register, tested, and copied to a callee-saved register only inside
  the `if`** is a helper that takes it by value: `if (g) { Destroy(g); g = NULL; }`. A local declared
  inside the `if`, a reference parameter or a macro do not give it (`NuPostEffectRelease`). Blocks of
  the form `{ T *x = <expr>; if (x != NULL) { ... } }` in our source cannot give the copy; they are the
  decompiler's picture of such helpers (`PostBlur7x7High`). Passing a parameter straight through makes
  no copy.
- **Half-merged bitfield stores** (`and r1, m1 / or r1, v1 / mov r2, r1 / and r2, m2 / or r2, v2`) are
  an inline setter on the struct pointer, `static inline void Set(T *t, a, b) { t->f1 = a;
  t->f2 = b; }`, called with constants. Assignments in the caller give two load and store pairs or one
  folded pair; with the folded form VC8 also dropped a later null test of the same pointer
  (`NuSpeedBlurFilter::render`).
- **`lea rC, [rA+rB]` behind uses of `[rA+rB+disp]`**, against our `mov rC, .. / add rC, rB`: the first
  uses address the element through the written-out expression (`WORLD->things[index].field`) and a
  pointer local, if any, starts later. The spot shows far away as a shifted rotation or swapped float
  operands (`DrawStatusMiniKit`, exact at the first try).
- **A struct copy emitted last member first** is two identical assignments merged:
  `if (A) { t = src; } else if (B) { t = src; }`, not `if (A || B)` (`DrawOffsetCode`; also a repeated
  outer condition in an `else if` chain, `GizPanel_GetAbsTargetPos`).
- **Which use of a parameter works in place**: the last use in source order works on the register
  itself, an earlier use gets the copy; an expression common to both branches is hoisted and becomes
  the first use. A named local before an `if`/`else` decides it (`LightObjectPool<T>::SetOccupied`:
  `i32 bit = index & 7;` first).
- **A 16-bit global kept in a register and passed with `push`**, where ours reads it with `movzx` at
  each use: the source assigns the global first and copies the local from it. A dword read of a 16-bit
  global means the sum stays in a 16-bit variable up to a 16-bit parameter (`DrawSubItems`), not that
  the global is wider.
- **A derived-to-base pointer adjustment** (`lea eax, [esi+4]` for passing `this` as its second base)
  gets a null test unless the optimiser has seen a plain load or store through the same pointer
  before; expanded `memset` stores do not count. Retail's null test with ours missing it means the
  field writes before it were a `memset` (`NetworkObjectManager::Init`).

## 15. Returns, guards and loops

### The last `if (c) return 1; return 0;` (U18)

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

### Return blocks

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

### Which return block a jump lands on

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

### Where EBX, EBP, ESI and EDI are pushed (shrink wrap)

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

### Loops and merged tails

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

## 16. Not explained

- The ordering key behind section 6 for compiler-derived offsets.
- The exact original statement in the empty report functions. A store to a function-level static makes
  some callers of `NuFileError` exact but leaves a body that is no longer a lone `ret`; the wanted form
  is a store the optimiser cannot see through in the caller that is still dead in the hook.
- The swapped pairs of `ForcedBackCode` (needs +2) and `Attracto_MoveCode`, and the remaining decisions
  of the x87 stack mapper on equal input.
- A store that retail emits later than every source order gives (store sinking in large functions), a
  copy of a loop bound that retail emits behind the zero-trip test (`AITriggerSetSysProcess`), and
  slot order in frames above 0x80 bytes where the sort permutes ties.
- Block placement: a shared return block in the middle of a function (`AddGameMsg`,
  `Stage5_Alt_Update`), and a join block with several predecessors laid out behind its first
  predecessor in retail and its last in ours (`SelectShopItem`, `TakeHitCode`).
- Why `TerrainDivideNonzeroPC` (54 bytes) is called and not inlined, and the inline cost of the
  `NETMESSAGE` constructor (the original was at least 8 nodes heavier than a pool helper plus four
  stores).
- `NuTexDestroy`: a register copy between two inlined helpers that twelve helper spellings did not
  place.
