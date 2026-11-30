# How VC8 picks registers

What decides which register a value gets, and a few neighbouring code generation choices
(sections 7 to 11), in Visual C++ 2005 SP1 (`c2.dll` 14.00.50727.762) with the
project flags (`/O2 /Gy /GS /MT`), and which ordinary source differences move it. Everything here was
measured with the real compiler on small test functions, one property varied at a time, and then
checked against functions that differed from retail only in registers. There is no compiler switch
that prints these decisions.

Microsoft's public symbol server has the symbol file for this exact `c2.dll`
(`c2.pdb`, 5,141 function names). The parts below marked *read from c2.dll* come from the disassembly
with those names and were confirmed by tracing the compiler in a debugger on micro-tests and on real
units; the other parts are the model that the measurements fit. Routine names from the symbol file
are given so that a rule can be found again.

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
loaded into a local *before* a store that might alias it stays a variable (section 3, `SetDrawGoldBrick`).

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

**Priority** (read from c2.dll, `Spillcosts`) is a sum over the basic blocks of the function:

    priority(v) = sum over blocks where v is referenced:      cost * pressure * weight
                - sum over blocks v is live through unused:   pressure * weight

- `cost` is 2 per reference of `v` in the block (an assignment counts like a use), less where the
  value could be used directly as a memory operand.
- `pressure` is the number of different register candidates referenced in that block. Candidates
  are the variables, and also every integer constant and every address of a global or function that
  the function uses more than once (section 8).
- `weight` is 1 in straight-line code and grows with loop depth.

So the black-box rule "count the references, loop uses weigh 4" is only the first approximation:

- Equal reference counts do not mean equal priority. A use in a crowded block weighs more than a use
  in a block that mentions one other value.
- Being live through a block without a use there **costs** priority. A long-lived variable that is
  used rarely loses against a short-lived one with the same count, and every branch or loop it
  lives across lowers it further.
- An `if` that splits a block, a statement moved into another block, or one more named value or
  repeated constant in a block changes the order of variables that the edit does not mention.

Measured loop weights for a lone variable, against a straight-line use counted as 1: 4 per use in a
loop plus 2 once for the loop, 12 plus 6 in a nested loop, 16 plus 8 three deep. A use inside an
`if`/`else`/`switch` arm counts in full.

**Ties** (`OrderGlobregs`, `InsertInList`) go to the variable whose first definition comes earlier
in the code, not the one declared first. The order of declarations without initialisers has no
effect at all (tested on micro-tests and on `GizBuildItMul`); the order of *initialised*
declarations matters only because it is the order of the assignments (I2, I43). A full tie goes to
the candidate with the higher internal number, which is what section 5 is about.

**Register choice** (`ChoosePhysReg`) is the fixed order above with one refinement: before falling
back to the order, the allocator adds preference weights for a register that would save a copy to
or from an already placed variable or a fixed register (return value, shift count), and takes the
strictly best one.

**A variable that gets no register** (`SpillOrDefer`): a variable stays in memory when a register
would not pay (a parameter with `n` straight-line uses has the benefit `2n - 2`, so one use never
earns a register), or when none is left. In the second case it is first retried with fewer allowed
registers, then deferred, and finally either spilled whole or **split** into one piece per block,
each piece competing on its own. A value that is in a register in one block and in memory in the
next, with a load or store where they meet, is one split variable. `EBP` has no rule of its own: it
is the seventh register of the order (the fourth for a variable live across a call), so a function
that uses `EBP` on one side only has one more value alive at the same time there, or the same
values in another priority order.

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

Read from c2.dll (`RegSimpleAssignBody`, `RegAssign`), this is one pass over the whole function in
layout order with a pointer that starts at `EAX` and is never reset. For each temporary:

1. **Hint, no turn.** If the temporary is defined by a plain copy from a register, the hint is that
   register; if by an address computation with only a base register, the base register; values
   that must end in a fixed register (return value, call result, shift count, dividend) have that
   one. A free hint register is taken and the rotation does not move. These are the rows with 0
   turns in the table. If the hinted register is busy the temporary takes a normal turn instead.
2. **Turn.** The first free register from the pointer on, among `EAX`, `ECX`, `EDX` only; the
   pointer moves behind it.
3. **All three busy.** The first free one of `ESI`, `EDI`, `EBX`, `EBP`, in that order, without a
   turn.
4. **Nothing free.** The register whose next use is farthest away is spilled.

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

## 5. Why unrelated edits flip a few functions

`BoulderSpawn` and the other functions of docs/fragile-flips.md have two candidates of equal
priority competing for the last free register (in `BoulderSpawn` only `EBX` is left: the frame is
aligned and a struct copy takes `ESI`/`EDI`). What breaks the tie is read from c2.dll and proven on
`BoulderSpawn`:

- The allocator also makes candidates for constants, among them the **address** of every global or
  function the function uses more than once. They sit in a table of 64 buckets
  (`ImmedHashTable`, `GrgImmedTupleHash`): an integer constant in bucket `value & 63`, an address in
  bucket `symbol id & 63`. The candidates are numbered in bucket order, and the numbers decide
  every full tie afterwards.
- The symbol id is one counter for the whole translation unit. A global, a function, a string
  literal, a float or double constant or a static local gets the next id when the unit first uses
  or defines it. Types, prototypes, unused declarations, comments and macros that expand to
  nothing create no symbol.

So everything the unit **uses** before a function shifts the ids of all symbols that come later,
and a function flips when two of its address constants change their order modulo 64. With `K`
extra externs referenced at the top of the unit `BoulderSpawn` is exact for `K` = 0 to 5, differs
for 6 to 49, is exact again for 50 to 69, and so on with period 64. A thousand dummy declarations
flip nothing because none of them is used. A header edit flips a function when it changes what is
used: an inline function that now gets compiled, a data definition, a new literal. Measured on
shared headers: one function declaration added or removed, or `(void)` changed to `(...)`, moved
unrelated non-exact functions by a few hundredths of a percent; a new struct view in
`nu3d_includes.h` took `BoulderSpawn` from exact to 83%.

What this means for the source:

- Retail's state is fixed by the symbols the original unit used before that function. A flip is
  therefore a measure of how far the preceding content of our unit is from the original (a helper
  missing or extra, data defined in another unit, literals merged or duplicated, a function at
  another place in the file), not chance.
- Do not tune headers or add uses to fix one function; a shift that repairs one function can break
  another in the same unit.
- A register-only difference in a function that takes the address of two or more globals or
  functions can be this effect and not a wrong body. If a uniform shift of the unit's ids makes it
  exact, leave the body alone. A scan of uniform shifts 1 to 63 over the first 17 units gained and
  lost nothing, so the effect is real but rare.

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
every ordinary empty function: VC8 deletes a call to any visible function that has no side effect
in its intermediate code, inlined or not, whether it is `static`, `__declspec(noinline)`, defined
before or after the caller, or built under `/Ob0`. A naked `ret` stub keeps the call and `ECX`/`EDX`
but loses `EAX`, so it was not the original either.

What reproduces retail is a function that

1. cannot be inlined at the call, and
2. has a body with one side effect that exists in the intermediate code and vanishes later: a
   store through a pointer to its own local.

```c
void PCGraphicsError(...) {
    i32 length;
    i32 *out = &length;
    *out = 0;
}
```

The body compiles to `ret`, the calls stay, and the caller knows that `EAX`, `ECX` and `EDX`
survive. It reads as what is left of a report function whose print was compiled out of the shipped
build (the formatted length written through an out pointer). The exact original statement is not
known; this stand-in was accepted by the project owner.

What keeps the call out of line differs by language:

- **C++ units, and C hooks whose header has a variadic prototype**: the function is variadic,
  defined before its callers. Calls with any number of arguments stay.
- **C hooks declared without a prototype** (`void NuFileError();` in the header): VC8 keeps a call
  out of line whenever its argument count differs from the definition's, and inlines and deletes
  it when the count matches. The definition therefore takes the format and the values of a full
  call, one parameter more than any caller in the shipped build passes:
  `void NuFileError(const char *format, i32 value0, i32 value1)` for callers that pass 0, 1 or 2
  arguments. A variadic definition behind an unprototyped declaration compiles under VC8 but is
  not valid C (other compilers reject it), so it is not used.

The rule that goes with it is predictive: **a one-byte function called from one unit only, at or
directly before that unit's address range, is that unit's own report function.** Our tree had
most of them in separate `*_diagnostic` files "so the calls stay", which is the wrong unit and
cost the callers their register knowledge. Seventeen hooks in thirteen units were moved on this
rule, each batch checked with a full match: 13 functions newly exact, none lost. Names that fold
to one address are one function (five names at 0x5f7490 are `PCGraphicsError`). Not every one-byte
function is local: 0x4ef7b0 (`NuFileRetry`) is external to its callers. Retail has 745 call sites
of one-byte functions in 365 callers.

After such a call the caller reloads memory and keeps registers, so a value retail still holds in
a register behind the call was a local in the original.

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

## 9. x87 operand order (U9, I25), `fxch` and pops (U16)

`fld A / fmul B` against `fld B / fmul A`. Read from c2.dll and confirmed with predicted
micro-tests: the optimizer sorts the operands of **every commutative operation** by an internal key
(`FactCanonSort`, key from `OptCmpHashVal`), larger key first. Code generation loads the first
operand and uses the second as the memory operand. The same sort orders the terms of a sum and the
operands of integer `add`, `imul`, `and` and `or`. The order the operands are written in matters
only between equal keys; `a * b` and `b * a` compile the same. I25 as written (left operand first)
is wrong.

The keys:

1. **Plain variables** sort by their symbol number in the function. Parameters are numbered from 1
   starting at the *last* parameter, then the locals in declaration order, then globals, statics
   and externs from 0x20 in the order of their **first reference in the function**. So a global is
   loaded before a local, a local before a parameter, a later local before an earlier one, an
   earlier parameter before a later one, and of two globals the one first mentioned later in the
   body. `use(B); return A * B;` gives `fld A / fmul B`.
2. **A field through a pointer that is used once** beats every plain variable. Of two fields the
   one whose pointer has the higher number is first, then the higher offset.
3. **A field through a pointer that sits in a compiler temporary** (the pointer is used more than
   once: `p->f += G`, `this->x` read again later): the key depends only on the number of that
   temporary modulo 4. A multiple of 4 loses against any variable (`fld G / fadd [eax+4]`); the
   other three residues win (`fld [eax+4] / fadd G`).
4. Constants sort last. A deeper subexpression is loaded before a shallower one.

Rule 3 is the source of the lone swapped pair that no rewrite of the expression fixes. The
temporary's number is taken from a per-function pool after optimization, so it depends on the
values the function created **before** the pair and on nothing after it. Statements that emit the
same instructions can leave a different number behind. Measured amounts for the code before the
pair:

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

Temporaries are recycled from a free list and keep their number, so over long distances the count
is not exact; the table holds for small functions and for the statements shortly before the pair.

Working order for a function whose float code differs only in such a pair: read which residue our
build has and which retail needs; then look at the statements before the pair for flag tests
(bitfield or mask), float values read twice (local or second read), increments written apart.
`Animate_DROIDEKA` and `Animate_SUPERBATTLEDROID` are exact this way: the second read of
`pad->input_magnitude` goes through a float local. 264 swapped pairs sit in 118 differing
functions; 33 functions differ in nothing else. `ForcedBackCode` (needs +2) and
`Attracto_MoveCode` stay open after some forty rewrites each.

Operand order is one family of float differences among several. The first float difference of the
431 differing functions with float code: 42% a value read, stored or cached a different number of
times (a cached local against a second read, a float local that is stored and reloaded, a store
that may alias and forces a reload), 21% this operand sort, 11% statement or load order, 7%
`fldz`/`fld1` kept on the stack by use count, 3% `fiadd m` against `fild`, and about 16% decisions
of the stack mapper on equal input.

**`fxch` before an operation** (`X87StkRaiseAndMapSrcsToST0X`): the operands arrive in sorted
order. With either on top there is no exchange. With neither on top, the operand that has its last
use here is exchanged to the top (the first one if both or neither die). Both on the stack and both
dying gives the popping form (`faddp`). When the first-sorted operand lives on and the other dies
the compiler emits `fld st(i)` and a popping operation instead. So a differing `fxch` means that
the operands sort the other way, that another value was loaded last before the operation, or that
one operand has a later use in one build only.

**Pops of dead values** (`InsertExitToEntryAdjustments`): float values get pseudo registers from
the same allocator as integers (section 2), and values that die on a branch edge are popped in
ascending register number, each at whatever depth it lies. `fstp st(1) / fstp st(0)` against
`fstp st(0)` twice therefore differ in which dead value has the lower register. Of two float
values of equal priority the one whose first reference is earlier gets the lower one. Natural
levers: the order in which the two values are first assigned or first used.

**A store and reload directly after a load** (`fld [p+f] / fstp [slot] / fld [slot]`) is a named
float local with two or more uses: `float v = p->field;`. Reading the field at each use gives
separate loads and `fcompp` instead of `fcomp st(1)` with a pop. 118 differing functions have
another count of such pairs.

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

### Return blocks

Retail shows one of two shapes at the end of a function with several guards:

- **one epilogue that jumps enter in the middle** (`pop esi / pop ebx / mov eax, 1 / pop ebp / ret`
  with jumps to the second and third instruction): several `return K;` statements with the same
  value, which VC8 merges into one block;
- **a separate `mov eax, K`, pops and `ret` for every failed guard**: *one* `return K;` behind an
  enclosing `if`, whose small block VC8 copies to every jump that reaches it. The copies are in
  guard order for `if (a && b && c) { ... }` and in reverse order for nested `if`s.

So more `ret` in retail than in ours means an enclosing `if` with a single return where we have
early returns, and fewer means the reverse (sharpens I17 and I58). `Action_SetPath` was exact at
the first compile from this prediction. Retail has more `ret` in 50 differing functions and fewer
in 23.

A variable initialised before a guard gives the guard a `ret` of its own:
`i32 i = 0; if (p == NULL) return 0; for (; i < n; ++i)` compiles to `jne +1 / ret`, while
`for (i = 0; ...)` jumps to the shared return (`TerrainFreeId`).

Loop shape names the loop condition: a guard and a bottom test is `for` or `while`; a bottom test
only is `do while` or a first test the compiler can fold; a top test with a backward `jmp` means
the condition was not a plain leading test (`a || b`, `?:`, an inlined function with its own
control flow). Only the first conjunct of `a && b` moves to the bottom.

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

A static global also shows at a single use: a value loaded from a global and kept in a register
across a store through an unrelated pointer says that the global is static, because for an
ordinary global VC8 reloads after every such store (`bgProcWorker`). Over the differing functions
109 globals have a store at another place; retail has it later for 66 of them.

**A value used once is computed at its use, a value used twice where it is defined.**
`int x = <expr>; ...; use(x);` with one use is substituted into the use. It moves down past calls
and stores as long as its operands cannot change on the way: parameters, other locals and
constants cross everything, a memory load stops in front of the first call or store that may
alias. With two or more uses the value is computed at its definition. An expression written out
twice (`fx + fwidth` at two calls) is computed once at its first occurrence, and its operands then
have two uses each and stay where they are. So:

- retail computes something early that ours computes at its use: the value had two or more uses
  in the original (the expression written out at each use, or the local read once more);
- retail computes at the use what ours computes early: the original had one use (we cache what it
  read once, or read twice what it read once).

`NuRndrLineRect2di` is exact with `fx + fwidth` and `fy + fheight` written out at each use. This
is the main source of instructions that move far; 329 differing functions have a moved instruction
that crosses a call.

**What the order does not depend on**, so that it is not worth trying: independent stores, load
and store pairs and calls keep their source order among themselves; the operands of a commutative
integer operation are sorted (section 9); the order of independent single-use definitions; where
the source first names a parameter (it is loaded one instruction after the load that precedes its
first use); the order of prologue pushes and epilogue pops, which follows the registers. Call
arguments are evaluated right to left and pushed one load late; pushes that come earlier are
register pressure.

## 12. Stack slots and frame size (replaces I71)

Read from c2.dll (`StkStackAlloc`, `CollectStackElements`, `ColorStackElements`) and confirmed by
micro-tests.

- Every stack value (local, parameter, compiler temporary) is counted once per operand occurrence
  in the final code. Loops do **not** weigh more here, unlike registers.
- The values are sorted by size ascending, then count descending. Between equal size and equal
  count the one whose **last** reference comes earlier is first; first use and declaration order
  play no part.
- Slots are made in that order. A value joins the newest slot whose users it does not overlap in
  lifetime and whose size is at least half its own, else it opens a new one. Lifetimes are the
  compiler's liveness, not source scopes. A local whose address is taken overlaps everything.
- The slots are re-sorted (count per byte, descending, with ties coming out permuted) only when
  the frame exceeds 0x80 bytes or the function has a `/GS` cookie. Below that the creation order
  stays: integers below a 12-byte vector whatever the counts, then by count. The first slot lies
  at the lowest address.
- Locals may be packed into a parameter's home slot when the function has no cookie. The
  parameter must be referenced at all, and every read of it from the stack must lie in the
  function's **first basic block**. If the frame is still 0x70 bytes or more afterwards, the
  packing is undone.

What it says about the source:

- Another frame size is another number or size of stack values, or another overlap of lifetimes:
  one local reused for two purposes against two locals, an inline helper's by-value parameter or
  result, a value that got a register on one side. 200 differing functions have another frame
  size.
- A pure permutation of slots in a frame under 0x80 names two locals whose operand counts or last
  uses are the other way round. Count the accesses per slot in retail and compare with ours: one
  of the two has one reference more or fewer (a cached field against a second read).
- Retail without a frame, writing a local into `[esp+4+4k]`, where ours has `push ecx` or
  `sub esp` and a slot of its own: the original read parameter `k` before any branch, typically
  `T *typed = (T *)param;` as an initialised declaration at the top, where ours casts the
  parameter at each use further down. The reverse says the original did not copy at the top.
  `edpartChangeDebrisPerSec`, `cbPtlChangeCutOff` and `cbPtlChangeCutOn` were exact at the first
  try; the editor menu callbacks are the common case.
- A `/GS` cookie appears for a local array of 1 or 2 byte elements longer than 4 bytes, or a
  struct that holds one. A cookie on one side only is a local of the wrong type: ours only, an
  invented byte array; retail only, a missing character buffer.
- `i32 n = 0;` at the declaration can give a stack slot and a store at entry where `n = 0;` as a
  statement before the first use gives a register (`GameObjectRotation`). Where a loop counter is
  initialised (`index = 0;` before the guarding `if`, or in the `for`) can move *other* variables
  between register and stack (`Action_SetMaxMovementRange`).

## 13. Inlining

Read from c2.dll (`ShouldInlineInlinee`, `InlineeIsTooBig`) and measured.

- A helper call that is the last thing its caller does (the last statement, the last statement of
  a final `if` block, `return H();`) is inlined at **any** size.
- Any other call is inlined only if the callee is tiny: about 12 plain field copies, 7 statements
  of the `a = b + c` kind, 5 if the callee contains a call or a branch; a little more inside a
  loop or with many arguments.
- The `inline` keyword, `static`, the number of callers and the definition order do not matter.
  `__forceinline` always wins. Retail was not built with `/Ob1`.
- A call to an empty variadic function (section 7) behind the helper call takes away the tail
  position, and inside a helper it makes the helper too big, although it leaves no code. An empty
  function with a fixed parameter list has no such effect.

So a big helper that retail inlined was called last in its caller and needs no mark, and a small
helper that retail calls where we inline had a trailing or inner report call in the original, or a
longer body (member-wise copies against a struct copy). Of the 58 `noinline` marks in the tree 50
were not needed and are gone. Check a mark removal with a full match and per-function percent, not
only the exact count: a first removal left the exact set alone and made 15 differing functions
worse.

A `static` or `static inline` free function that is inlined everywhere still leaves a standalone
copy in the object, in retail as in ours; that is where retail's uncalled copies of small helpers
come from. If retail has no such copy, the helper was a member function defined in its class.

## 14. Marks of an inlined helper or a second variable

VC8 does not emit a register copy when an expression is assigned to a local; it computes straight
into the local's register. These shapes in retail therefore name something the original had and
our flattened source lacks.

- **A `mov regB, regA` that only retail has** is a second source variable for one value:
  1. an inlined method or helper called on a value just stored or loaded; its `this` or parameter
     is the second variable (`OcclusionManager::BeginFrame`: `building_set->Clear();`, not the two
     member stores written out);
  2. a memory expression read twice in a conditional: `size = member->size > 0 ? member->size :
     type->size;` gives `mov ecx, [..] / test ecx, ecx / mov edi, ecx`, the local-and-`if` form
     loads straight into `EDI` (`NetChangedReplicator::CheckSumObject`);
  3. a value stored into a field and read back into the local: `info.connection = &path->...;
     connection = info.connection;` (`Action_GoToOriginalPath`).

  Retail-only copies: 136 spots in about 112 functions; ours-only (the reverse): 90 in about 75.
- **A value loaded into a scratch register, tested, and copied to a callee-saved register only
  inside the `if`** is a helper that takes it by value: `if (g) { Destroy(g); g = NULL; }`. A local
  declared inside the `if`, a reference parameter or a macro do not give it (`NuPostEffectRelease`).
  Blocks of the form `{ T *x = <expr>; if (x != NULL) { ... } }` in our source cannot give the
  copy; they are the decompiler's picture of such helpers (`PostBlur7x7High`).
- **Half-merged bitfield stores** (`and r1, m1 / or r1, v1 / mov r2, r1 / and r2, m2 / or r2, v2`)
  are an inline setter on the struct pointer, `static inline void Set(T *t, a, b) { t->f1 = a;
  t->f2 = b; }`, called with constants. Assignments in the caller give two load and store pairs or
  one folded pair (`NuSpeedBlurFilter::render`).
- **`lea rC, [rA+rB]` behind uses of `[rA+rB+disp]`** against our `mov rC, .. / add rC, rB`: the
  first uses address the element through the written-out expression
  (`WORLD->things[index].field`) and a pointer local, if any, starts later. Our decompiled bodies
  nearly always start with `T *p = &WORLD->things[index];`. The spot shows far away as a shifted
  rotation or swapped float operands. `DrawStatusMiniKit` was exact at the first try; 55 differing
  functions have another count of such `lea`.
- **A struct copy emitted last member first** is two identical assignments merged:
  `if (A) { t = src; } else if (B) { t = src; }`, not `if (A || B)` (`DrawOffsetCode`).
- **Which use of a parameter works in place**: the last use in source order works on the register
  itself, an earlier use gets the copy. A named local as its own statement before an `if`/`else`
  decides it (`LightObjectPool<T>::SetOccupied`: `i32 bit = index & 7;` first).
- **A 16-bit global kept in a register and passed with `push`**, where ours reads it with `movzx`
  at each use: the source assigns the global first and copies the local from it. A dword read of
  a 16-bit global means the sum stays in a 16-bit variable up to a 16-bit parameter, not that the
  global is wider.
- **`mov dl, cl / and dl, 0x40`** is `if (x & 0x40) v = A; else v = B;`; the `?:` form copies the
  whole register. **`fimul [mem]`** is an int in memory times a float literal; a `double` constant
  or cast gives `fild` and `fmul qword`.

Folding single-use locals or hoisting repeated loads in bulk is not a lever: 362 folds in 235
differing functions left 109 unchanged, made 107 worse and 18 better.

## 15. What the research of 2026-11-29 found about the remaining differences

1,283 functions differed (1.18 MB) when these rules were collected. The share of differing
functions follows size alone, which is what independent small errors give; no single shared cause
was found. Ruled out as shared causes, each by a scan or a bulk test over the whole tree: another
compiler revision or other options, wrong types and struct layouts (under 5% of the differing
functions), bitfields against masks, bulk `static`, helper macros, folding of locals. A random
sample of 36 differing functions gave 9 of 12 exact under 512 bytes, 5 of 12 up to 2 KB and none
of 12 above, at 3 to 16 compiles per solved function; by bytes the causes were source structure
36%, statement order 14%, types 12%, value placement 10%, x87 9%, register allocation 8%, block
shape 8%.

## 16. Not explained

- The ordering key behind section 4 for compiler-derived offsets.
- The exact original statement in the empty report functions (section 7).
- The swapped pairs of `ForcedBackCode` and `Attracto_MoveCode` (section 9), and the remaining
  decisions of the x87 stack mapper on equal input.
- A store that retail emits later than every source order gives (store sinking in large
  functions), the position of a shared return block in the middle of a function
  (`NuStringTableGetById`), and slot order in frames above 0x80 bytes where the sort permutes ties.
- Why `TerrainDivideNonzeroPC` (54 bytes) is called and not inlined.

## 17. Where EBX, EBP, ESI and EDI are pushed (shrink wrap)

Read from the compiler's `MscShrinkWrap`, which runs when the prologue is generated. It is skipped for
functions with a `/GS` cookie or an aligned frame; those push everything at entry.

For each of the four registers the compiler builds a region: the blocks where the register is mentioned
on some path before and on some path after. The push goes to the region's entry. If the region has more
than one entry, or is entered through a jump, the push moves up to the common dominator, usually the
function entry. The pops start at the region's exits and are widened round by round (the successors of
an exit join the region) until every pop site jumps straight to the exit block.

At this stage every `return` statement, and falling off the end, is its own block that sets the result
and jumps to the exit. That gives the source reading:

| retail | our build | the original source |
|---|---|---|
| pushes at entry | pushes late, behind the guards | the guards do not return on their own: `if (ok) { body } return k;`, or shared closing statements behind the `if` |
| pushes late | pushes at entry | early guards with their own `return` |

`eduiMenuProcessInput` is the model case. The push position often follows from another difference
(a value in another register, an inlined helper, a different loop shape); check the first differing
instruction before applying this.

## 18. Which return block a jump lands on

Found by experiment, not read from the compiler.

- Separate statements `if (a) return k; if (b) return k;` keep the first return block right behind its
  test. Later identical returns jump backward to it.
- One chain `if (a || b) return k;`, and a `return` in a `switch` case, put the return block out of line
  at the end, reached by forward jumps. The function's exit sits behind the block laid out last.
- If that out-of-line block equals an earlier `return k`, the exit ends up behind the earliest one.
- Return blocks inside loops are moved behind the exit later and do not count.

So backward jumps to an early return block in retail mean separate guards (`ActionMusicFn`,
`NuStringTableGetById`, `FindNearestBreak`), and forward jumps to one block at the end mean one chain.
The rule is per function: `FindNextBreak` matches with the chain its sibling had to give up.

## 19. Order of two stores of the same value

`a = b = 0;` stores `b` first and leaves the stack slots where the packing rule of section 12 puts them.
Two separate statements store in statement order. Use the chain when retail stores the second variable
first with unchanged slots (`AITriggerSetSysProcess`). Not explained: a copy of a loop bound that retail
emits behind the zero-trip test.
