# How VC8 picks registers

What decides which register a value gets in Visual C++ 2005 SP1 (`c2.dll` 14.00.50727.762) with the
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

## 7. Not explained

- The exact form of the loop weight (4, 12, 16 per use for depths 1 to 3, plus half a use per loop) is
  measured, not derived; a use under an `if` inside a loop weighed 6.
- The ordering key behind section 4 for compiler-derived offsets.
- What breaks an exact priority tie (section 5).
- U8 (an immediate replaced by a register known to hold the value) was not studied here.
